// SPDX-License-Identifier: Apache-2.0
#include "app_controls.h"

#include <stdbool.h>
#include <stdint.h>

#include "bsp/esp_mosaico.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_timer.h"

#define AI_KEY_TICK_MS 20U
#define AI_KEY_DEBOUNCE_US 40000LL

static const char *TAG = "app_controls";

static struct {
    esp_gsp_handle_t ui;
    app_buddy_handle_t controller;
    void *timer;
    bool raw_pressed;
    bool stable_pressed;
    int64_t raw_changed_us;
} s_controls;

static bool ai_key_pressed(void)
{
    return gpio_get_level(BSP_BUTTON_AI_GPIO) == BSP_BUTTON_ACTIVE_LEVEL;
}

/* Runs on the GSP render task. On a debounced press edge toggle the black
 * sleep layer; the controller hides every interactive layer while asleep, so
 * touching the dark panel cannot approve or navigate. */
static void ai_key_tick(esp_gsp_handle_t ui, void *ctx)
{
    (void)ui;
    (void)ctx;
    if (!s_controls.controller) {
        return;
    }
    const int64_t now_us = esp_timer_get_time();
    const bool pressed = ai_key_pressed();
    if (pressed != s_controls.raw_pressed) {
        s_controls.raw_pressed = pressed;
        s_controls.raw_changed_us = now_us;
        return;
    }
    if (pressed == s_controls.stable_pressed ||
            (now_us - s_controls.raw_changed_us) < AI_KEY_DEBOUNCE_US) {
        return;
    }
    s_controls.stable_pressed = pressed;
    if (!pressed) {
        return; /* act on the press edge only */
    }
    const bool was_asleep = app_buddy_screen_asleep(s_controls.controller);
    app_buddy_set_screen_asleep(s_controls.controller, !was_asleep);
    ESP_LOGI(TAG, "AI key: %s", was_asleep ? "wake screen" : "screen sleep");
}

esp_err_t app_controls_start(esp_gsp_handle_t ui, app_buddy_handle_t controller)
{
    if (ui == NULL || controller == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    if (s_controls.timer != NULL) {
        return ESP_OK;
    }

    const gpio_config_t config = {
        .pin_bit_mask = 1ULL << BSP_BUTTON_AI_GPIO,
                             .mode = GPIO_MODE_INPUT,
                             .pull_up_en = GPIO_PULLUP_ENABLE,
                             .pull_down_en = GPIO_PULLDOWN_DISABLE,
                             .intr_type = GPIO_INTR_DISABLE,
    };
    esp_err_t err = gpio_config(&config);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "AI key GPIO%d config failed: %s", BSP_BUTTON_AI_GPIO,
                 esp_err_to_name(err));
        return err;
    }

    s_controls.ui = ui;
    s_controls.controller = controller;
    s_controls.raw_pressed = ai_key_pressed();
    s_controls.stable_pressed = s_controls.raw_pressed;
    s_controls.raw_changed_us = esp_timer_get_time();
    s_controls.timer = esp_gsp_timer_create(ui, AI_KEY_TICK_MS, ai_key_tick, NULL);
    if (s_controls.timer == NULL) {
        ESP_LOGE(TAG, "AI key GSP timer allocation failed");
        s_controls.controller = NULL;
        return ESP_ERR_NO_MEM;
    }
    ESP_LOGI(TAG, "AI key ready (GPIO%d, active low): short press toggles screen sleep/wake",
             BSP_BUTTON_AI_GPIO);
    return ESP_OK;
}
