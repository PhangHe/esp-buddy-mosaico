// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "app_buddy.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Opaque device link that owns the Buddy protocol core and NimBLE transport. */
typedef struct app_buddy_ble *app_buddy_ble_handle_t;

/** Start the real BLE link for controller and begin its 10 Hz UI update timer.
 * ui/controller/out_handle must be non-NULL and ui, controller must outlive the link.
 * NVS must be initialized by the caller before this call. On failure *out_handle is NULL,
 * an ESP-IDF error code is returned, and partial resources are released when their
 * teardown succeeds; an incomplete teardown retains callback context and logs it. */
esp_err_t app_buddy_ble_create(esp_gsp_handle_t ui, app_buddy_handle_t controller,
                               app_buddy_ble_handle_t *out_handle);

#ifdef __cplusplus
}
#endif
