// SPDX-License-Identifier: Apache-2.0
#include "app_orientation.h"

#include <stddef.h>

#include "app_orientation_logic.h"
#include "bsp/esp_mosaico.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#define SAMPLE_PERIOD_MS 20u
#define TASK_STACK_BYTES 4096u
#define TASK_PRIORITY 3u
#define DIAGNOSTIC_PERIOD_MS 5000u

static const char *TAG = "app_orientation";

static QueueHandle_t s_rotation_queue;
static bool s_started;

/*
 * The BMI270 is mounted 90 degrees clockwise relative to the display
 * (ESP-Mosaico-Claw mosaic_imu_platform.c). Convert the sensor frame into
 * the user-facing display frame: display right = +sensor Y, display up =
 * -sensor X, display normal = +sensor Z. In that frame an upright board
 * reads (0, +1, 0) g and a face-up board reads (0, 0, +1) g.
 */
static void sensor_to_display(float sx, float sy, float sz,
                              float *dx, float *dy, float *dz)
{
    *dx = sy;
    *dy = -sx;
    *dz = sz;
}

/*
 * Bench calibration on the v1.2 board (2026-12-26): after turning the device
 * 90 degrees clockwise, BSP_DISPLAY_ROTATE_270 left the header on the right
 * edge (picture still clockwise from the viewer), while ROTATE_90 brings it
 * upright. Hence the BSP angle tracks the device's clockwise rotation
 * directly: display = theta. bsp_display_set_rotation() applies the matching
 * touch transform with the same angle.
 */
static uint16_t display_rotation_for_device_cw(uint16_t cw_degrees)
{
    return cw_degrees;
}

static void orientation_task(void *arg)
{
    (void)arg;
    const app_orientation_config_t config = app_orientation_default_config();
    app_orientation_state_t state;
    app_orientation_logic_init(&state);
    TickType_t last_wake = xTaskGetTickCount();
    uint32_t last_diagnostic_ms = 0;
    bool first_sample_logged = false;
    bool was_shaking = false;
    unsigned read_errors = 0;

    for (;;) {
        float sx = 0.0f, sy = 0.0f, sz = 0.0f;
        float gx_raw = 0.0f, gy_raw = 0.0f, gz_raw = 0.0f;
        esp_err_t err = bsp_imu_get_accel(&sx, &sy, &sz);
        if (err == ESP_OK) {
            err = bsp_imu_get_gyro(&gx_raw, &gy_raw, &gz_raw);
        }
        if (err != ESP_OK) {
            if (read_errors++ == 0u || (read_errors % 100u) == 0u) {
                ESP_LOGW(TAG, "BMI270 read failed (%s); holding orientation", esp_err_to_name(err));
            }
            xTaskDelayUntil(&last_wake, pdMS_TO_TICKS(SAMPLE_PERIOD_MS));
            continue;
        }
        read_errors = 0;

        float ax = 0.0f, ay = 0.0f, az = 0.0f;
        float gx = 0.0f, gy = 0.0f, gz = 0.0f;
        sensor_to_display(sx, sy, sz, &ax, &ay, &az);
        sensor_to_display(gx_raw, gy_raw, gz_raw, &gx, &gy, &gz);

        const uint32_t now_ms = (uint32_t)(esp_timer_get_time() / 1000);
        uint16_t cw_degrees = 0;
        if (app_orientation_logic_update(&state, &config,
                                         ax, ay, az, gx, gy, gz,
                                         now_ms, &cw_degrees)) {
            const uint16_t display_degrees = display_rotation_for_device_cw(cw_degrees);
            (void)xQueueOverwrite(s_rotation_queue, &display_degrees);
            ESP_LOGI(TAG, "orientation settled: device=%u deg CW -> display=%u deg "
                     "(accel %.2f %.2f %.2f)",
                     (unsigned)cw_degrees, (unsigned)display_degrees,
                     (double)ax, (double)ay, (double)az);
        }

        if (!first_sample_logged) {
            ESP_LOGI(TAG, "BMI270 ready: raw accel=(%.2f %.2f %.2f) gyro=(%.0f %.0f %.0f); "
                     "display accel=(%.2f %.2f %.2f), theta=%.0f deg",
                     (double)sx, (double)sy, (double)sz,
                     (double)gx_raw, (double)gy_raw, (double)gz_raw,
                     (double)ax, (double)ay, (double)az, (double)state.theta_deg);
            first_sample_logged = true;
        }

        if (state.shaking && !was_shaking) {
            ESP_LOGI(TAG, "shake detected: holding orientation");
        }
        was_shaking = state.shaking;

        if (last_diagnostic_ms == 0u || (now_ms - last_diagnostic_ms) >= DIAGNOSTIC_PERIOD_MS) {
            ESP_LOGI(TAG, "IMU theta=%.0f deg, target cw=%u deg, display=%u deg, "
                     "accel=(%.2f %.2f %.2f), gyr=(%.0f %.0f %.0f)%s",
                     (double)state.theta_deg, (unsigned)state.applied_cw_deg,
                     (unsigned)bsp_display_get_rotation(),
                     (double)ax, (double)ay, (double)az,
                     (double)gx, (double)gy, (double)gz,
                     state.shaking ? " [shaking]" : "");
            last_diagnostic_ms = now_ms;
        }

        xTaskDelayUntil(&last_wake, pdMS_TO_TICKS(SAMPLE_PERIOD_MS));
    }
}

esp_err_t app_orientation_start(void)
{
    if (s_started) {
        return ESP_OK;
    }

    const bsp_imu_config_t imu_config = BSP_IMU_CONFIG_DEFAULT();
    ESP_RETURN_ON_ERROR(bsp_imu_init(), TAG, "BMI270 init failed");
    esp_err_t err = bsp_imu_start(&imu_config);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "BMI270 start failed: %s", esp_err_to_name(err));
        (void)bsp_imu_deinit();
        return err;
    }

    s_rotation_queue = xQueueCreate(1, sizeof(uint16_t));
    if (s_rotation_queue == NULL) {
        ESP_LOGE(TAG, "orientation queue allocation failed");
        (void)bsp_imu_deinit();
        return ESP_ERR_NO_MEM;
    }
    if (xTaskCreate(orientation_task, "app_orientation", TASK_STACK_BYTES, NULL,
                    TASK_PRIORITY, NULL) != pdPASS) {
        ESP_LOGE(TAG, "orientation task allocation failed");
        vQueueDelete(s_rotation_queue);
        s_rotation_queue = NULL;
        (void)bsp_imu_deinit();
        return ESP_ERR_NO_MEM;
    }

    s_started = true;
    ESP_LOGI(TAG, "IMU auto-rotate ready: BMI270 @0x%02X, 50 Hz, stable=%ums",
             BSP_IMU_I2C_ADDR, (unsigned)app_orientation_default_config().stable_ms);
    return ESP_OK;
}

bool app_orientation_take_rotation(uint16_t *degrees, uint32_t timeout_ms)
{
    if (s_rotation_queue == NULL || degrees == NULL) {
        return false;
    }
    const TickType_t ticks = timeout_ms == UINT32_MAX ? portMAX_DELAY : pdMS_TO_TICKS(timeout_ms);
    return xQueueReceive(s_rotation_queue, degrees, ticks) == pdTRUE;
}
