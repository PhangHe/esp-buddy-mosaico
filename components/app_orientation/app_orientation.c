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

static void orientation_task(void *arg)
{
    (void)arg;
    const app_orientation_config_t config = app_orientation_default_config();
    app_orientation_state_t state;
    app_orientation_logic_init(&state);
    TickType_t last_wake = xTaskGetTickCount();
    uint32_t last_diagnostic_ms = 0;
    bool first_sample_logged = false;
    unsigned read_errors = 0;

    for (;;) {
        float ax = 0.0f, ay = 0.0f, az = 0.0f;
        const esp_err_t err = bsp_imu_get_accel(&ax, &ay, &az);
        if (err != ESP_OK) {
            if (read_errors++ == 0u || (read_errors % 100u) == 0u) {
                ESP_LOGW(TAG, "BMI270 read failed (%s); holding orientation",
                         esp_err_to_name(err));
            }
            xTaskDelayUntil(&last_wake, pdMS_TO_TICKS(SAMPLE_PERIOD_MS));
            continue;
        }
        read_errors = 0;

        const uint32_t now_ms = (uint32_t)(esp_timer_get_time() / 1000);
        uint16_t rotation = 0;
        if (app_orientation_logic_update(&state, &config, ax, ay, az,
                                         now_ms, &rotation)) {
            (void)xQueueOverwrite(s_rotation_queue, &rotation);
            ESP_LOGI(TAG, "orientation settled: raw accel=(%.2f %.2f %.2f) "
                     "-> presenter rotation=%u deg",
                     (double)ax, (double)ay, (double)az, (unsigned)rotation);
        }

        if (!first_sample_logged) {
            ESP_LOGI(TAG, "BMI270 first sample: raw accel=(%.2f %.2f %.2f); "
                     "using the official Vibe Mode orientation mapping",
                     (double)ax, (double)ay, (double)az);
            first_sample_logged = true;
        }

        if (last_diagnostic_ms == 0u || (now_ms - last_diagnostic_ms) >= DIAGNOSTIC_PERIOD_MS) {
            ESP_LOGI(TAG, "IMU raw=(%.2f %.2f %.2f), orientation=%u deg, "
                     "candidate=%u deg%s",
                     (double)ax, (double)ay, (double)az,
                     (unsigned)state.orientation, (unsigned)state.candidate,
                     state.candidate_valid ? "" : " (none)");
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
    ESP_LOGI(TAG, "IMU auto-rotate ready: BMI270 @0x%02X, 50 Hz, official "
             "dominant-axis rule (z<0.80, ratio 1.7, stable=%ums)",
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
