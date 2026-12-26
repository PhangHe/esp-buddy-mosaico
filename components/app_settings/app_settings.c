// SPDX-License-Identifier: Apache-2.0
#include "app_settings.h"

#include <stddef.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "nvs.h"

#define SETTINGS_NAMESPACE "buddy_settings"
#define SETTINGS_KEY_BRIGHTNESS "brightness"
#define SETTINGS_KEY_HAPTICS "haptics"
#define SETTINGS_KEY_SOUND "sound"

static const char *TAG = "app_settings";

static portMUX_TYPE s_lock = portMUX_INITIALIZER_UNLOCKED;
static app_settings_t s_settings = {
    .brightness = APP_SETTINGS_BRIGHTNESS_DEFAULT,
    .haptics = true,
    .sound = true,
};
static nvs_handle_t s_nvs;
static bool s_nvs_ready;

static uint8_t clamp_brightness(uint8_t percent)
{
    if (percent < APP_SETTINGS_BRIGHTNESS_MIN) {
        return APP_SETTINGS_BRIGHTNESS_MIN;
    }
    if (percent > APP_SETTINGS_BRIGHTNESS_MAX) {
        return APP_SETTINGS_BRIGHTNESS_MAX;
    }
    return percent;
}

static esp_err_t persist_u8(const char *key, uint8_t value)
{
    if (!s_nvs_ready) {
        return ESP_ERR_INVALID_STATE;
    }
    esp_err_t err = nvs_set_u8(s_nvs, key, value);
    if (err == ESP_OK) {
        err = nvs_commit(s_nvs);
    }
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "persist %s failed: %s", key, esp_err_to_name(err));
    }
    return err;
}

esp_err_t app_settings_start(void)
{
    /* Start from defaults on every boot so a missing/corrupt key is harmless. */
    app_settings_t loaded = {
        .brightness = APP_SETTINGS_BRIGHTNESS_DEFAULT,
        .haptics = true,
        .sound = true,
    };
    esp_err_t open_err = nvs_open(SETTINGS_NAMESPACE, NVS_READWRITE, &s_nvs);
    if (open_err != ESP_OK) {
        ESP_LOGW(TAG, "NVS namespace unavailable (%s); using defaults",
                 esp_err_to_name(open_err));
        s_nvs_ready = false;
    } else {
        s_nvs_ready = true;
        uint8_t value = 0;
        if (nvs_get_u8(s_nvs, SETTINGS_KEY_BRIGHTNESS, &value) == ESP_OK) {
            loaded.brightness = clamp_brightness(value);
        }
        if (nvs_get_u8(s_nvs, SETTINGS_KEY_HAPTICS, &value) == ESP_OK) {
            loaded.haptics = value != 0U;
        }
        if (nvs_get_u8(s_nvs, SETTINGS_KEY_SOUND, &value) == ESP_OK) {
            loaded.sound = value != 0U;
        }
    }

    taskENTER_CRITICAL(&s_lock);
    s_settings = loaded;
    taskEXIT_CRITICAL(&s_lock);
    ESP_LOGI(TAG, "settings: brightness=%u%% haptics=%s sound=%s",
             (unsigned)loaded.brightness, loaded.haptics ? "on" : "off",
             loaded.sound ? "on" : "off");
    return open_err;
}

void app_settings_get(app_settings_t *out)
{
    if (out == NULL) {
        return;
    }
    taskENTER_CRITICAL(&s_lock);
    *out = s_settings;
    taskEXIT_CRITICAL(&s_lock);
}

esp_err_t app_settings_set_brightness(uint8_t percent)
{
    const uint8_t clamped = clamp_brightness(percent);
    taskENTER_CRITICAL(&s_lock);
    s_settings.brightness = clamped;
    taskEXIT_CRITICAL(&s_lock);
    return persist_u8(SETTINGS_KEY_BRIGHTNESS, clamped);
}

esp_err_t app_settings_set_haptics(bool enabled)
{
    taskENTER_CRITICAL(&s_lock);
    s_settings.haptics = enabled;
    taskEXIT_CRITICAL(&s_lock);
    return persist_u8(SETTINGS_KEY_HAPTICS, enabled ? 1U : 0U);
}

esp_err_t app_settings_set_sound(bool enabled)
{
    taskENTER_CRITICAL(&s_lock);
    s_settings.sound = enabled;
    taskEXIT_CRITICAL(&s_lock);
    return persist_u8(SETTINGS_KEY_SOUND, enabled ? 1U : 0U);
}
