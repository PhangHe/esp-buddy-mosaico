// SPDX-License-Identifier: Apache-2.0
#include "app_buddy.h"
#include "app_buddy_ble.h"
#include "app_controls.h"
#include "app_display.h"
#include "app_feedback.h"
#include "app_orientation.h"
#include "app_settings.h"
#include "esp_iris.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "iris_ota_support.h"
#include "iris_screen_mirror.h"
#include "nvs_flash.h"
#include "ui_bundle.h"

static const char *TAG = "mosaico_buddy";

/* The composition root retains owned handles and never reaches into component state. */
static struct {
    esp_gsp_handle_t ui;
    app_buddy_handle_t controller;
    app_buddy_ble_handle_t link;
} s_app;

static void show_link_unavailable(void)
{
    const app_buddy_state_t state = {
        .link = APP_BUDDY_LINK_UNAVAILABLE,
    };
    app_buddy_apply(s_app.controller, &state);
}

static void on_brightness_preview(void *ctx, uint8_t percent)
{
    (void)ctx;
    const esp_err_t err = app_display_request_brightness(percent);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "queue brightness preview %u failed: %s",
                 (unsigned)percent, esp_err_to_name(err));
    }
}

static void on_brightness_commit(void *ctx, uint8_t percent)
{
    (void)ctx;
    (void)app_display_request_brightness(percent);
    const esp_err_t err = app_settings_set_brightness(percent);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "persist brightness %u failed: %s",
                 (unsigned)percent, esp_err_to_name(err));
    }
}

static void on_haptics_changed(void *ctx, bool enabled)
{
    (void)ctx;
    const esp_err_t err = app_settings_set_haptics(enabled);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "persist haptics failed: %s", esp_err_to_name(err));
    }
    ESP_LOGI(TAG, "arrival haptics %s", enabled ? "on" : "off");
}

static void on_sound_changed(void *ctx, bool enabled)
{
    (void)ctx;
    const esp_err_t err = app_settings_set_sound(enabled);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "persist sound failed: %s", esp_err_to_name(err));
    }
    ESP_LOGI(TAG, "arrival sound %s", enabled ? "on" : "off");
}

static const app_buddy_settings_listener_t s_settings_listener = {
    .brightness_preview = on_brightness_preview,
    .brightness_commit = on_brightness_commit,
    .haptics_changed = on_haptics_changed,
    .sound_changed = on_sound_changed,
};

void app_main(void)
{
    ESP_ERROR_CHECK_WITHOUT_ABORT(esp_iris_boot_probe());
    const esp_err_t nvs_err = nvs_flash_init();
    if (nvs_err != ESP_OK) {
        ESP_LOGW(TAG, "NVS unavailable (%s); BLE bonding cannot work", esp_err_to_name(nvs_err));
    }
    const esp_err_t settings_err = app_settings_start();
    if (settings_err != ESP_OK) {
        ESP_LOGW(TAG, "settings storage unavailable (%s); using defaults",
                 esp_err_to_name(settings_err));
    }
    /* Recovery must remain reachable even when the UI bundle cannot be loaded. */
    iris_ota_support_start();

    esp_gsp_config_t config;
    const esp_err_t err = ui_bundle_open(&config);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "GSP UI unavailable (0x%x); Recovery RPC remains active", err);
        return;
    }
    esp_gsp_esp_lcd_config_t display;
    const esp_err_t display_err = app_display_init(&display);
    if (display_err != ESP_OK) {
        ESP_LOGE(TAG, "Display unavailable (0x%x); Recovery RPC remains active", display_err);
        return;
    }
    ESP_ERROR_CHECK(iris_screen_mirror_init());
    ESP_ERROR_CHECK(esp_gsp_esp_lcd_start(&config, &display, &s_app.ui));
    ESP_ERROR_CHECK(iris_screen_mirror_attach(s_app.ui));
    ESP_ERROR_CHECK(app_buddy_create(s_app.ui, &s_app.controller));

    app_buddy_set_settings_listener(s_app.controller, &s_settings_listener);
    app_settings_t settings;
    app_settings_get(&settings);
    app_buddy_set_settings(s_app.controller, &(app_buddy_settings_t) {
        .brightness = settings.brightness,
        .haptics = settings.haptics,
        .sound = settings.sound,
    });
    (void)app_display_request_brightness(settings.brightness);

    /* Battery gauge, approval-arrival haptics and the prompt chime are
     * device-local and optional: failure must not block BLE or the UI. */
    const esp_err_t feedback_err = app_feedback_start();
    if (feedback_err != ESP_OK) {
        ESP_LOGW(TAG, "battery/feedback unavailable (%s); continuing without it",
                 esp_err_to_name(feedback_err));
    }
    const esp_err_t controls_err = app_controls_start(s_app.ui, s_app.controller);
    if (controls_err != ESP_OK) {
        ESP_LOGW(TAG, "AI key controls unavailable (%s); continuing without sleep toggle",
                 esp_err_to_name(controls_err));
    }

    if (nvs_err == ESP_OK) {
        const esp_err_t ble_err = app_buddy_ble_create(s_app.ui, s_app.controller, &s_app.link);
        if (ble_err == ESP_OK) {
            ESP_LOGI(TAG, "ESP Buddy ready: open ESP Buddy in DeepSeek Harness to connect");
        } else {
            ESP_LOGE(TAG, "BLE link unavailable (%s); showing offline state", esp_err_to_name(ble_err));
            show_link_unavailable();
        }
    } else {
        show_link_unavailable();
    }

    /* Keep the main task as the display lifecycle owner. The orientation task
     * and slider callbacks only queue targets; GSP pause/brightness/rotation/
     * resume is serialized here. */
    const esp_err_t orientation_err = app_orientation_start();
    const bool orientation_ok = orientation_err == ESP_OK;
    if (orientation_err != ESP_OK) {
        ESP_LOGW(TAG, "IMU auto-rotate unavailable (%s); continuing without rotation",
                 esp_err_to_name(orientation_err));
    }
    for (;;) {
        uint8_t brightness = 0;
        while (app_display_take_brightness(&brightness)) {
            const esp_err_t brightness_err = app_display_set_brightness(&s_app.ui, brightness);
            if (brightness_err != ESP_OK) {
                ESP_LOGE(TAG, "display brightness %u failed: %s",
                         (unsigned)brightness, esp_err_to_name(brightness_err));
                break;
            }
        }

        uint16_t degrees = 0;
        if (!orientation_ok) {
            vTaskDelay(pdMS_TO_TICKS(20));
            continue;
        }
        if (!app_orientation_take_rotation(&degrees, 20u)) {
            continue;
        }
        esp_err_t rotate_err = ESP_FAIL;
        for (unsigned attempt = 0; attempt < 3 && rotate_err != ESP_OK; ++attempt) {
            rotate_err = app_display_rotate(&s_app.ui, degrees);
            if (rotate_err != ESP_OK) {
                vTaskDelay(pdMS_TO_TICKS(50));
            }
        }
        if (rotate_err == ESP_OK) {
            ESP_LOGI(TAG, "screen rotated to %u deg", (unsigned)degrees);
        } else {
            ESP_LOGE(TAG, "screen rotation to %u deg failed: %s",
                     (unsigned)degrees, esp_err_to_name(rotate_err));
        }
    }
}
