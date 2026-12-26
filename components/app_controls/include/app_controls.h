// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "app_buddy.h"
#include "esp_err.h"
#include "esp_gsp.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Start AI-key polling for the screen sleep toggle.
 *
 * A debounced short press of the AI button (GPIO7, active low) toggles the
 * controller's black sleep layer: screen on -> sleep, sleep -> wake. The key is
 * polled from a 20 ms GSP timer, so the callback runs on the GSP render task
 * and mutates the controller without cross-task races. Call once after
 * app_buddy_create(); failure only logs in main and leaves the UI unaffected.
 */
esp_err_t app_controls_start(esp_gsp_handle_t ui, app_buddy_handle_t controller);

#ifdef __cplusplus
}
#endif
