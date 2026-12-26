// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

#define APP_SETTINGS_BRIGHTNESS_MIN 20U
#define APP_SETTINGS_BRIGHTNESS_MAX 100U
#define APP_SETTINGS_BRIGHTNESS_DEFAULT 80U

/** Persisted user preferences for screen brightness and approval cues. */
typedef struct {
    uint8_t brightness; /**< 20..100; applied through the display lifecycle task. */
    bool haptics;       /**< Approval-arrival vibration enabled. */
    bool sound;         /**< Approval-arrival chime enabled. */
} app_settings_t;

/** Load preferences from the app's own NVS namespace (`buddy_settings`).
 * Missing/corrupt values fall back to 80 %, haptics on, sound on. Never
 * modifies Vibe Mode's `vibe_prefs`/`sysmeta` entries. Returns ESP_OK when RAM
 * defaults were loaded even if NVS was unavailable (writes will then fail). */
esp_err_t app_settings_start(void);

/** Copy the current saved/in-memory snapshot. Thread-safe. */
void app_settings_get(app_settings_t *out);

/** Update and persist one setting. Brightness is clamped to 20..100. The
 * in-memory value changes even if the NVS write fails; the write error is
 * returned for logging. */
esp_err_t app_settings_set_brightness(uint8_t percent);
esp_err_t app_settings_set_haptics(bool enabled);
esp_err_t app_settings_set_sound(bool enabled);

#ifdef __cplusplus
}
#endif
