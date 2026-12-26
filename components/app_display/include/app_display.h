// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "esp_err.h"
#include "esp_gsp_esp_lcd.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Initialize the BSP display and optional touch; fill non-NULL out_config.
 * Call once at boot before GSP; hardware ownership and timing: ../README.md.
 * Returns ESP_OK or an initialization error; output unchanged on failure. */
esp_err_t app_display_init(esp_gsp_esp_lcd_config_t *out_config);

/**
 * Rotate the display and touch transform inside the borrowed presenter.
 *
 * Quiesces GSP/presenter first, calls esp_display_presenter_set_rotation(),
 * resumes GSP (which forces a full redraw) and waits for that frame to flush.
 * Call from the application/display lifecycle task only: it serializes display
 * lifecycle changes. `degrees` must be 0, 90, 180 or 270. `*ui` is updated if
 * the GSP pause/resume pair reports a replacement handle. CO5300 MADCTL and the
 * BSP touch transform stay at rotation 0.
 */
esp_err_t app_display_rotate(esp_gsp_handle_t *ui, uint16_t degrees);

/** Queue the latest display brightness (0..100) for the display lifecycle
 * task. Non-blocking; repeated previews coalesce to the latest value. */
esp_err_t app_display_request_brightness(uint8_t percent);

/** Take the latest queued brightness request, if the value differs from the
 * last applied one. Call only from the display lifecycle task. */
bool app_display_take_brightness(uint8_t *out_percent);

/** Apply brightness through the CO5300 command while GSP is paused, then
 * resume/flush. Call only from the display lifecycle task (the same task that
 * rotates the display). */
esp_err_t app_display_set_brightness(esp_gsp_handle_t *ui, uint8_t percent);

#ifdef __cplusplus
}
#endif
