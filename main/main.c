// SPDX-License-Identifier: Apache-2.0
#include "app_buddy.h"
#include "app_buddy_ble.h"
#include "app_display.h"
#include "esp_iris.h"
#include "esp_log.h"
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

void app_main(void)
{
    ESP_ERROR_CHECK_WITHOUT_ABORT(esp_iris_boot_probe());
    const esp_err_t nvs_err = nvs_flash_init();
    if (nvs_err != ESP_OK) {
        ESP_LOGW(TAG, "NVS unavailable (%s); BLE bonding cannot work", esp_err_to_name(nvs_err));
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

    if (nvs_err == ESP_OK) {
        const esp_err_t ble_err = app_buddy_ble_create(s_app.ui, s_app.controller, &s_app.link);
        if (ble_err == ESP_OK) {
            ESP_LOGI(TAG, "ESP Buddy ready: open ESP Buddy in DeepSeek Harness to connect");
            return;
        }
        ESP_LOGE(TAG, "BLE link unavailable (%s); showing offline state", esp_err_to_name(ble_err));
    }
    show_link_unavailable();
}
