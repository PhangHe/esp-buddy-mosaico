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
 * Rotate the CO5300 panel and its touch transform at runtime.
 *
 * Quiesces GSP first, applies bsp_display_set_rotation(), resumes GSP (which
 * forces a full redraw) and waits for that frame to flush. Call from the
 * application/display lifecycle task only: it serializes display lifecycle
 * changes. `degrees` must be 0, 90, 180 or 270. `*ui` is updated if the GSP
 * pause/resume pair reports a replacement handle.
 */
esp_err_t app_display_rotate(esp_gsp_handle_t *ui, uint16_t degrees);

#ifdef __cplusplus
}
#endif
