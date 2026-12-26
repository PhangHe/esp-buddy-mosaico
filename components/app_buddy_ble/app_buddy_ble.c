// SPDX-License-Identifier: Apache-2.0
#include "app_buddy_ble.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app_feedback.h"
#include "esp_desktop_buddy/core.h"
#include "esp_desktop_buddy/snapshot.h"
#include "esp_desktop_buddy/transport_ble.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "sdkconfig.h"

#define BUDDY_LINK_TICK_MS 100U
#define BUDDY_ADVERTISING_NAME "DeepSeek-Mosaico"

static const char *TAG = "buddy_ble";

struct app_buddy_ble {
    esp_gsp_handle_t ui;
    app_buddy_handle_t controller;
    esp_desktop_buddy_t *buddy;
    esp_desktop_buddy_transport_ble_t *transport;
    void *timer;
    SemaphoreHandle_t time_lock;
    bool has_time;
    int64_t time_epoch;
    int32_t time_tz_offset;
    int64_t time_synced_us;
    bool core_action_failed;
    char outstanding_prompt_id[APP_BUDDY_PROMPT_ID_MAX];
    char message[CONFIG_ESP_DESKTOP_BUDDY_MESSAGE_MAX + 1U];
    char entries[APP_BUDDY_ENTRY_ROWS][CONFIG_ESP_DESKTOP_BUDDY_ENTRY_STRING_MAX + 1U];
    char prompt_id[CONFIG_ESP_DESKTOP_BUDDY_PROMPT_ID_MAX + 1U];
    char prompt_tool[CONFIG_ESP_DESKTOP_BUDDY_PROMPT_TOOL_MAX + 1U];
    char prompt_hint[CONFIG_ESP_DESKTOP_BUDDY_PROMPT_HINT_MAX + 1U];
    char feedback_prompt_id[APP_BUDDY_PROMPT_ID_MAX];
    bool feedback_prompt_known;
    uint32_t applied;
    uint32_t actions;
};

static void on_buddy_event(void *ctx, const esp_desktop_buddy_event_t *event)
{
    struct app_buddy_ble *link = ctx;
    if (!link || !event) {
        return;
    }
    if (event->type == ESP_DESKTOP_BUDDY_EVENT_ERROR) {
        if (event->data.error.kind == ESP_DESKTOP_BUDDY_ERROR_ACTION &&
                xSemaphoreTake(link->time_lock, pdMS_TO_TICKS(10)) == pdTRUE) {
            link->core_action_failed = true;
            xSemaphoreGive(link->time_lock);
        }
        return;
    }
    if (event->type != ESP_DESKTOP_BUDDY_EVENT_TIME_SYNC) {
        return;
    }
    const esp_desktop_buddy_time_sync_t *sync = &event->data.time_sync;
    if (!esp_desktop_buddy_time_sync_valid(sync)) {
        return;
    }
    if (xSemaphoreTake(link->time_lock, pdMS_TO_TICKS(10)) == pdTRUE) {
        link->has_time = true;
        link->time_epoch = sync->epoch;
        link->time_tz_offset = sync->tz_offset;
        link->time_synced_us = esp_timer_get_time();
        xSemaphoreGive(link->time_lock);
    }
}

static bool take_core_action_failure(struct app_buddy_ble *link)
{
    bool failed = false;
    if (xSemaphoreTake(link->time_lock, pdMS_TO_TICKS(10)) == pdTRUE) {
        failed = link->core_action_failed;
        link->core_action_failed = false;
        xSemaphoreGive(link->time_lock);
    }
    return failed;
}

static void remember_outstanding_prompt(struct app_buddy_ble *link, const char *prompt_id)
{
    if (!prompt_id) {
        link->outstanding_prompt_id[0] = '\0';
        return;
    }
    size_t len = strnlen(prompt_id, sizeof(link->outstanding_prompt_id) - 1U);
    memcpy(link->outstanding_prompt_id, prompt_id, len);
    link->outstanding_prompt_id[len] = '\0';
}

static app_buddy_link_t transport_link(const struct app_buddy_ble *link,
                                       esp_desktop_buddy_transport_ble_state_t *out_state)
{
    memset(out_state, 0, sizeof(*out_state));
    if (link->transport &&
            esp_desktop_buddy_transport_ble_get_state(link->transport, out_state) != ESP_OK) {
        memset(out_state, 0, sizeof(*out_state));
    }
    if (out_state->connected && out_state->encrypted && out_state->subscribed &&
            out_state->tx_ready) {
        return APP_BUDDY_LINK_CONNECTED;
    }
    if (out_state->has_passkey) {
        return APP_BUDDY_LINK_PAIRING;
    }
    if (out_state->connected) {
        return APP_BUDDY_LINK_CONNECTING;
    }
    return APP_BUDDY_LINK_ADVERTISING;
}

static void fill_time(const struct app_buddy_ble *link, app_buddy_state_t *state)
{
    bool has_time = false;
    int64_t epoch = 0;
    int32_t tz_offset = 0;
    int64_t synced_us = 0;

    if (xSemaphoreTake(link->time_lock, pdMS_TO_TICKS(10)) == pdTRUE) {
        has_time = link->has_time;
        epoch = link->time_epoch;
        tz_offset = link->time_tz_offset;
        synced_us = link->time_synced_us;
        xSemaphoreGive(link->time_lock);
    }
    if (!has_time) {
        return;
    }
    const int64_t elapsed_us = esp_timer_get_time() - synced_us;
    const int64_t elapsed_seconds = elapsed_us > 0 ? elapsed_us / 1000000LL : 0;
    state->has_time = true;
    state->local_epoch = epoch + (int64_t)tz_offset + elapsed_seconds;
}

static void fill_state(struct app_buddy_ble *link, app_buddy_state_t *state)
{
    memset(state, 0, sizeof(*state));

    esp_desktop_buddy_transport_ble_state_t transport_state;
    state->link = transport_link(link, &transport_state);
    state->bonded = transport_state.bonded;
    state->has_passkey = transport_state.has_passkey;
    state->passkey = transport_state.passkey;
    fill_time(link, state);

    app_feedback_power_t power;
    app_feedback_power_get(&power);
    state->battery_valid = power.valid;
    state->battery_percent = power.percent;
    state->battery_charging = power.charging;

    esp_desktop_buddy_snapshot_info_t info;
    if (esp_desktop_buddy_get_snapshot_info(link->buddy, &info) != ESP_OK) {
        return;
    }
    state->has_state = info.has_state;
    state->live = info.live;
    state->total = info.total;
    state->running = info.running;
    state->waiting = info.waiting;
    state->tokens = info.tokens;
    state->has_context = info.context_value_valid && info.context_window_valid;
    state->context_value = info.context_value;
    state->context_window = info.context_window;

    if (info.has_state) {
        link->message[0] = '\0';
        if (esp_desktop_buddy_get_message(link->buddy, link->message, sizeof(link->message),
                                          NULL) == ESP_OK) {
            state->message = link->message;
        }
        size_t count = 0U;
        if (esp_desktop_buddy_get_entry_count(link->buddy, &count) == ESP_OK) {
            if (count > APP_BUDDY_ENTRY_ROWS) {
                count = APP_BUDDY_ENTRY_ROWS;
            }
            for (size_t i = 0; i < count; ++i) {
                link->entries[i][0] = '\0';
                if (esp_desktop_buddy_get_entry(link->buddy, i, link->entries[i],
                                                sizeof(link->entries[i]), NULL) == ESP_OK &&
                        link->entries[i][0]) {
                    state->entries[state->entry_count++] = link->entries[i];
                }
            }
        }
    }

    if (info.prompt_present) {
        link->prompt_id[0] = '\0';
        link->prompt_tool[0] = '\0';
        link->prompt_hint[0] = '\0';
        bool have_id =
            esp_desktop_buddy_get_prompt_id(link->buddy, link->prompt_id,
                                            sizeof(link->prompt_id), NULL) == ESP_OK &&
            link->prompt_id[0];
        (void)esp_desktop_buddy_get_prompt_tool(link->buddy, link->prompt_tool,
                                                sizeof(link->prompt_tool), NULL);
        (void)esp_desktop_buddy_get_prompt_hint(link->buddy, link->prompt_hint,
                                                sizeof(link->prompt_hint), NULL);
        if (have_id) {
            /* Getters take the core lock separately. Re-read the id after the
             * text copies and drop a torn prompt; the next tick retries. */
            char id_check[APP_BUDDY_PROMPT_ID_MAX] = {0};
            if (esp_desktop_buddy_get_prompt_id(link->buddy, id_check,
                                                sizeof(id_check), NULL) != ESP_OK ||
                    strcmp(id_check, link->prompt_id) != 0) {
                have_id = false;
            }
        }
        if (have_id) {
            state->prompt_active = true;
            state->prompt_hint_truncated = info.prompt_hint_truncated;
            state->prompt_id = link->prompt_id;
            state->prompt_tool = link->prompt_tool;
            state->prompt_hint = link->prompt_hint;
        }
    }
}

/* Ring/vibrate once when a new live permission prompt becomes visible. A
 * prompt whose state is merely stale is remembered but does not fire until it
 * becomes live; reopening the same prompt id after a reply failure does not
 * repeat the cue. */
static void track_prompt_feedback(struct app_buddy_ble *link,
                                  const app_buddy_state_t *state)
{
    const char *prompt_id = state->prompt_id;
    const bool has_prompt = state->link == APP_BUDDY_LINK_CONNECTED &&
                            state->has_state && state->prompt_active && prompt_id &&
                            prompt_id[0];
    if (!has_prompt) {
        link->feedback_prompt_known = false;
        link->feedback_prompt_id[0] = '\0';
        return;
    }
    if (!state->live) {
        return;
    }
    if (link->feedback_prompt_known &&
            strcmp(link->feedback_prompt_id, prompt_id) == 0) {
        return;
    }
    (void)snprintf(link->feedback_prompt_id, sizeof(link->feedback_prompt_id), "%s", prompt_id);
    link->feedback_prompt_known = true;
    if (app_buddy_screen_asleep(link->controller)) {
        app_buddy_set_screen_asleep(link->controller, false);
        ESP_LOGI(TAG, "approval arrived; waking screen for prompt %s", prompt_id);
    }
    app_feedback_approval_arrived();
    ESP_LOGI(TAG, "approval arrived; queued haptic+sound cue for prompt %s", prompt_id);
}

static void link_tick(esp_gsp_handle_t ui, void *ctx)
{
    (void)ui;
    struct app_buddy_ble *link = ctx;
    if (!link || !link->controller) {
        return;
    }

    if (take_core_action_failure(link)) {
        if (app_buddy_reopen_prompt(link->controller, link->outstanding_prompt_id)) {
            ESP_LOGW(TAG, "core rejected permission reply; prompt reopened");
        }
        link->outstanding_prompt_id[0] = '\0';
    }

    app_buddy_state_t state;
    fill_state(link, &state);
    track_prompt_feedback(link, &state);
    app_buddy_apply(link->controller, &state);
    link->applied++;

    app_buddy_action_t action;
    while (app_buddy_take_action(link->controller, &action)) {
        const esp_err_t err = action.decision == APP_BUDDY_DECISION_ALLOW_ONCE ?
                              esp_desktop_buddy_prompt_approve_once(link->buddy, action.prompt_id) :
                              esp_desktop_buddy_prompt_deny(link->buddy, action.prompt_id);
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "permission reply failed: %s", esp_err_to_name(err));
            if (app_buddy_reopen_prompt(link->controller, action.prompt_id)) {
                ESP_LOGW(TAG, "prompt reopened after reply failure");
            }
            link->outstanding_prompt_id[0] = '\0';
        } else {
            link->actions++;
            remember_outstanding_prompt(link, action.prompt_id);
            ESP_LOGI(TAG, "permission %s for prompt %s",
                     action.decision == APP_BUDDY_DECISION_ALLOW_ONCE ? "allow_once" : "deny",
                     action.prompt_id);
        }
    }
}

esp_err_t app_buddy_ble_create(esp_gsp_handle_t ui, app_buddy_handle_t controller,
                               app_buddy_ble_handle_t *out_handle)
{
    if (!out_handle) {
        return ESP_ERR_INVALID_ARG;
    }
    *out_handle = NULL;
    if (!ui || !controller) {
        return ESP_ERR_INVALID_ARG;
    }

    struct app_buddy_ble *link = calloc(1U, sizeof(*link));
    if (!link) {
        return ESP_ERR_NO_MEM;
    }
    link->ui = ui;
    link->controller = controller;
    link->time_lock = xSemaphoreCreateMutex();
    if (!link->time_lock) {
        free(link);
        return ESP_ERR_NO_MEM;
    }

    esp_desktop_buddy_config_t core_config = {
        .event_sink = {
            .on_event = on_buddy_event,
            .ctx = link,
        },
        .handlers = {0},
    };
    esp_err_t err = esp_desktop_buddy_new(&core_config, &link->buddy);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Buddy core init failed: %s", esp_err_to_name(err));
        vSemaphoreDelete(link->time_lock);
        free(link);
        return err;
    }

    esp_desktop_buddy_transport_ble_config_t transport_config = {
        .buddy = link->buddy,
        .advertising_name_override = BUDDY_ADVERTISING_NAME,
        .security = {
            .bonding = true,
            .mitm = true,
            .secure_connections = true,
            .io_capability = ESP_DESKTOP_BUDDY_TRANSPORT_BLE_IO_CAP_DISPLAY_ONLY,
        },
        .on_event = NULL,
        .event_ctx = NULL,
    };
    err = esp_desktop_buddy_transport_ble_new(&transport_config, &link->transport);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "BLE transport init failed: %s", esp_err_to_name(err));
        const esp_err_t cleanup_err = esp_desktop_buddy_delete(link->buddy);
        if (cleanup_err == ESP_OK) {
            vSemaphoreDelete(link->time_lock);
            free(link);
        } else {
            ESP_LOGE(TAG, "Buddy core teardown failed (%s); retaining link context",
                     esp_err_to_name(cleanup_err));
        }
        return err;
    }

    /* Apply an initial advertising snapshot before installing the periodic
     * timer so the first visible frame is already the waiting layer. */
    link_tick(ui, link);
    link->timer = esp_gsp_timer_create(ui, BUDDY_LINK_TICK_MS, link_tick, link);
    if (!link->timer) {
        ESP_LOGE(TAG, "could not create UI link timer");
        esp_err_t cleanup_err = esp_desktop_buddy_transport_ble_delete(link->transport);
        if (cleanup_err == ESP_OK) {
            cleanup_err = esp_desktop_buddy_delete(link->buddy);
        }
        if (cleanup_err == ESP_OK) {
            vSemaphoreDelete(link->time_lock);
            free(link);
        } else {
            /* Never free callback context while the core may still emit events. */
            ESP_LOGE(TAG, "teardown incomplete (%s); retaining link context",
                     esp_err_to_name(cleanup_err));
        }
        return ESP_ERR_NO_MEM;
    }

    ESP_LOGI(TAG, "BLE peripheral %s ready", BUDDY_ADVERTISING_NAME);
    *out_handle = link;
    return ESP_OK;
}
