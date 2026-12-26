// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_gsp.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Opaque Buddy UI controller; created for one GSP handle, never shared across UI loops. */
typedef struct app_buddy *app_buddy_handle_t;

/** Link state shown by the connection chip and the waiting/pairing overlays. */
typedef enum {
    APP_BUDDY_LINK_ADVERTISING = 0,
    APP_BUDDY_LINK_PAIRING,
    APP_BUDDY_LINK_CONNECTING,
    APP_BUDDY_LINK_CONNECTED,
    APP_BUDDY_LINK_UNAVAILABLE,
} app_buddy_link_t;

/** Decision sent by the user for the active approval prompt. */
typedef enum {
    APP_BUDDY_DECISION_ALLOW_ONCE = 0,
    APP_BUDDY_DECISION_DENY,
} app_buddy_decision_t;

#define APP_BUDDY_ENTRY_ROWS 4U
#define APP_BUDDY_PROMPT_ID_MAX 129U  /* 128-byte protocol id plus NUL */
#define APP_BUDDY_PROMPT_TOOL_MAX 96U
#define APP_BUDDY_PROMPT_HINT_MAX 1025U

/** Value snapshot supplied by a link adapter; borrowed strings stay valid for the apply call. */
typedef struct {
    app_buddy_link_t link;              /**< Current BLE/link phase. */
    bool simulated;                     /**< True for Host preview data (shows the SIM badge). */
    bool bonded;                        /**< BLE link is bonded (shown on the connection page). */
    bool has_passkey;                   /**< Pairing passkey is valid while link == PAIRING. */
    uint32_t passkey;                   /**< Six-digit BLE passkey, 0..999999. */
    bool has_state;                     /**< At least one Buddy state update has been received. */
    bool live;                          /**< Most recent update is still fresh. */
    uint32_t total;                     /**< Total sessions in the aggregate. */
    uint32_t running;                   /**< Running sessions in the aggregate. */
    uint32_t waiting;                   /**< Sessions waiting for approval. */
    uint64_t tokens;                    /**< Aggregate token total across sessions. */
    bool has_context;                   /**< Context estimate is available. */
    uint64_t context_value;             /**< Estimated context tokens in use. */
    uint64_t context_window;            /**< Context window limit in tokens. */
    bool has_time;                      /**< Time has been synchronized from the Host. */
    int64_t local_epoch;                /**< Local wall-clock Unix seconds for the clock. */
    bool battery_valid;                 /**< Device fuel-gauge reading is available. */
    uint8_t battery_percent;            /**< Battery state-of-charge, 0..100. */
    bool battery_charging;              /**< Fuel gauge reports positive charge current. */
    const char *message;                /**< Optional activity message (UTF-8), may be NULL; up to 256 bytes. */
    size_t entry_count;                 /**< Number of valid entries[], clamped to APP_BUDDY_ENTRY_ROWS. */
    const char *entries[APP_BUDDY_ENTRY_ROWS]; /**< Recent session summaries (UTF-8), may be NULL; up to 256 bytes each. */
    bool prompt_active;                 /**< A permission prompt is pending; shown only while has_state && live. */
    bool prompt_hint_truncated;         /**< Hint text was truncated by the Buddy core; UI still ellipsizes. */
    const char *prompt_id;              /**< Pending prompt identifier (non-empty, <=128 bytes) when prompt_active. */
    const char *prompt_tool;            /**< Tool name for the prompt (<=64 bytes). */
    const char *prompt_hint;            /**< Human-readable prompt body (UTF-8, <=1024 bytes). */
} app_buddy_state_t;

/** User decision waiting to be sent to the Host by the link adapter. */
typedef struct {
    app_buddy_decision_t decision;      /**< Chosen permission decision. */
    const char *prompt_id;              /**< Tap-time prompt id, borrowed until the next accepted action or destroy. */
} app_buddy_action_t;

/** User-adjustable device settings shown in the swipe-down settings drawer. */
typedef struct {
    uint8_t brightness; /**< Display brightness percentage (20..100). */
    bool haptics;       /**< Approval-arrival vibration enabled. */
    bool sound;         /**< Approval-arrival chime enabled. */
} app_buddy_settings_t;

/** Settings callbacks. They run on the GSP render task; keep them short and
 * hand hardware work (brightness pause/resume, NVS writes) to the owner. */
typedef struct {
    void (*brightness_preview)(void *ctx, uint8_t percent);
    void (*brightness_commit)(void *ctx, uint8_t percent);
    void (*haptics_changed)(void *ctx, bool enabled);
    void (*sound_changed)(void *ctx, bool enabled);
    void *ctx;
} app_buddy_settings_listener_t;

/** Create a controller for ui and register button callbacks; caller owns *out_handle.
 * ui/out_handle must be non-NULL. Returns ESP_GSP_OK or a GSP error and clears on failure. */
esp_gsp_err_t app_buddy_create(esp_gsp_handle_t ui, app_buddy_handle_t *out_handle);

/** Unregister callbacks and release the controller. Call only after GSP dispatch is quiesced;
 * ui must still be alive. Retains the handle if callback removal fails. */
esp_gsp_err_t app_buddy_destroy(app_buddy_handle_t *handle);

/** Apply one state snapshot and advance the confirmation timer. Call serially on the UI loop
 * (for example from a 10 Hz GSP timer). Passing NULL applies an offline/unavailable snapshot. */
void app_buddy_apply(app_buddy_handle_t handle, const app_buddy_state_t *state);

/** Return true once for a decision made since the last call; the prompt_id is borrowed. */
bool app_buddy_take_action(app_buddy_handle_t handle, app_buddy_action_t *out_action);

/** Re-show the prompt after the adapter could not enqueue its reply.
 * prompt_id must be the id returned by app_buddy_take_action; only that active prompt is reopened.
 * Returns true when local prompt state changed; the next app_buddy_apply makes it visible. */
bool app_buddy_reopen_prompt(app_buddy_handle_t handle, const char *prompt_id);

/** Show or hide the black sleep layer (AI key toggle). While asleep all
 * interactive layers are hidden and touch callbacks are ignored; BLE state,
 * approvals and feedback keep updating underneath. Call on the GSP render
 * task (for example from a GSP timer callback). */
void app_buddy_set_screen_asleep(app_buddy_handle_t handle, bool asleep);

/** Return the current sleep-layer state (false before the first toggle). */
bool app_buddy_screen_asleep(app_buddy_handle_t handle);

/** Set the initial or restored UI state for brightness and the two switches.
 * Call after create and before showing the drawer; does not invoke callbacks. */
void app_buddy_set_settings(app_buddy_handle_t handle, const app_buddy_settings_t *settings);

/** Register (or clear, with NULL) callbacks for user changes in Settings.
 * Invoked from the render task after the control state has changed. */
void app_buddy_set_settings_listener(app_buddy_handle_t handle,
                                     const app_buddy_settings_listener_t *listener);

#ifdef __cplusplus
}
#endif
