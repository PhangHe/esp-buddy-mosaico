// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * ESP-Mosaico BMI270 screen rotation (device-only).
 *
 * The task reads the BMI270 at 50 Hz and classifies the placement into four
 * screen orientations. Tilted/upright placements are classified from gravity;
 * when the board is flat, the gyroscope tracks turns until the next upright
 * sample. Shake-like samples freeze the estimate. A settled quadrant produces
 * one queued display rotation (0/90/180/270 degrees).
 *
 * `app_orientation_take_rotation()` is called by the main/display lifecycle
 * task, which serializes the actual GSP pause -> panel rotation -> resume with
 * app_display_rotate(). This component never touches GSP or the panel.
 *
 * Call app_orientation_start() once after app_display_init() succeeded.
 * Returns ESP_OK, or an error when the BMI270 could not be initialized or the
 * task could not be allocated (the caller can continue without auto-rotate).
 */
esp_err_t app_orientation_start(void);

/**
 * Wait for a pending display rotation in degrees. Returns false on timeout or
 * invalid state. A single pending target keeps the latest request.
 */
bool app_orientation_take_rotation(uint16_t *degrees, uint32_t timeout_ms);

#ifdef __cplusplus
}
#endif
