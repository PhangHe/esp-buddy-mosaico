// SPDX-License-Identifier: Apache-2.0
#include "app_buddy.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bundle_gsp.h"

/* Caches are sized for the maximum Kconfig ranges of the Buddy core plus NUL. */
#define MESSAGE_CACHE_BYTES 257U
#define ENTRY_CACHE_BYTES 257U
#define RESULT_CACHE_BYTES 64U
#define WAIT_TITLE_CACHE_BYTES 64U
#define WAIT_HINT_CACHE_BYTES 192U
#define WAIT_PILL_CACHE_BYTES 32U
#define PASSKEY_CACHE_BYTES 12U
#define PAGE_INDICATOR_CACHE_BYTES 12U
#define RESULT_TICKS 15U
#define APP_BUDDY_PAGE_COUNT 3U
#define BATTERY_LOW_PERCENT 20U
#define SETTINGS_BRIGHTNESS_MIN 20U
#define SETTINGS_BRIGHTNESS_MAX 100U
#define SETTINGS_BRIGHTNESS_DEFAULT 80U

typedef esp_err_t (*buddy_text_setter_t)(esp_gsp_handle_t, const char *);
typedef esp_err_t (*buddy_visibility_setter_t)(esp_gsp_handle_t, bool);

typedef enum {
    BUDDY_STATE_WORKING = 0,
    BUDDY_STATE_IDLE,
    BUDDY_STATE_WAITING,
    BUDDY_STATE_STANDBY,
    BUDDY_STATE_COUNT,
} buddy_state_kind_t;

struct app_buddy {
    esp_gsp_handle_t ui;
    esp_err_t last_error;
    bool ui_ready;

    /* Visibility caches: every boolean is the last value accepted by GSP. */
    bool shown_main;
    bool shown_waiting;
    bool shown_pairing;
    bool shown_prompt;
    bool shown_result;
    bool shown_sleep;
    bool shown_state[BUDDY_STATE_COUNT];
    bool shown_bond_yes;
    bool shown_bond_no;
    bool shown_sync_yes;
    bool shown_sync_no;
    bool shown_result_ring_allow;
    bool shown_result_ring_deny;
    bool shown_sim;
    bool shown_page_prev_btn;
    bool shown_page_prev_off;
    bool shown_page_next_btn;
    bool shown_page_next_off;
    bool shown_battery_value;
    bool shown_battery_charging;
    bool shown_battery_low;

    /* Approval state. Everything stays in this UI loop except the GSP
     * callbacks which call these helpers on the same render task. */
    bool prompt_known;
    bool prompt_interactive;
    bool resolved_active;
    bool pending_action;
    app_buddy_decision_t pending_decision;
    char pending_prompt_id[APP_BUDDY_PROMPT_ID_MAX];
    uint8_t result_ticks;
    bool result_allow;
    char active_prompt_id[APP_BUDDY_PROMPT_ID_MAX];
    char prompt_tool[APP_BUDDY_PROMPT_TOOL_MAX];
    char prompt_body[APP_BUDDY_PROMPT_HINT_MAX];

    uint8_t current_page;
    bool main_visible;
    bool screen_asleep;
    bool want_main;
    bool want_waiting;
    bool want_pairing;
    bool want_prompt;
    bool want_result;
    bool settings_drawer_active;
    bool settings_input_enabled;
    bool page_flow_enabled;
    app_buddy_settings_t settings;
    app_buddy_settings_listener_t settings_listener;

    char message[MESSAGE_CACHE_BYTES];
    char entry_text[ENTRY_CACHE_BYTES];
    char count_total_text[16];
    char count_running_text[16];
    char count_waiting_text[16];
    char tokens_text[24];
    char usage_counts_text[96];
    char context_pct_text[16];
    char context_used_text[24];
    char context_window_text[24];
    char foot_tokens_text[24];
    char foot_context_text[16];
    char clock_text[8];
    char passkey_text[PASSKEY_CACHE_BYTES];
    char wait_title_text[WAIT_TITLE_CACHE_BYTES];
    char wait_hint_text[WAIT_HINT_CACHE_BYTES];
    char wait_pill_text[WAIT_PILL_CACHE_BYTES];
    char result_title_text[RESULT_CACHE_BYTES];
    char page_indicator_text[PAGE_INDICATOR_CACHE_BYTES];
    char brightness_label_text[8];
    char battery_value_text[8];
    char battery_charging_text[24];
    char battery_low_text[24];
    int32_t context_bar_percent;
};

static void note_error(struct app_buddy *buddy, esp_err_t err)
{
    if (err != ESP_OK && buddy->last_error == ESP_OK) {
        buddy->last_error = err;
    }
}

/* Bounded UTF-8 copy for internal caches; does not split a multibyte sequence. */
static void copy_utf8(char *dst, size_t cap, const char *src)
{
    if (!dst || !cap) {
        return;
    }
    if (!src) {
        dst[0] = '\0';
        return;
    }
    size_t len = strlen(src);
    if (len >= cap) {
        len = cap - 1U;
        while (len > 0U && ((unsigned char)src[len] & 0xC0U) == 0x80U) {
            --len;
        }
    }
    memcpy(dst, src, len);
    dst[len] = '\0';
}

static void apply_text(struct app_buddy *buddy, char *cache, size_t cap, const char *value,
                       buddy_text_setter_t setter)
{
    if (!value) {
        value = "";
    }
    if (strcmp(cache, value) == 0) {
        return;
    }
    const esp_err_t err = setter(buddy->ui, value);
    if (err == ESP_OK) {
        copy_utf8(cache, cap, value);
    } else {
        note_error(buddy, err);
    }
}

static void apply_visibility(struct app_buddy *buddy, bool *shown, bool visible,
                             buddy_visibility_setter_t setter)
{
    if (buddy->ui_ready && *shown == visible) {
        return;
    }
    const esp_err_t err = setter(buddy->ui, visible);
    if (err == ESP_OK) {
        *shown = visible;
    } else {
        note_error(buddy, err);
    }
}

/* PageFlow and Drawer are structural gesture candidates: they need explicit
 * enabled state rather than relying on another layer covering them. The
 * settings edge pull is allowed only on an awake main page; while the Drawer
 * is moving/open, the underlying horizontal PageFlow is disabled so a swipe
 * cannot change pages underneath the modal sheet. */
static void apply_interaction_gates(struct app_buddy *buddy)
{
    const bool awake = !buddy->screen_asleep;
    const bool main_awake = buddy->want_main && awake;
    const bool enable_settings = main_awake;
    if (buddy->settings_input_enabled != enable_settings) {
        const esp_err_t err = gsp_buddy_settings_drawer_set_enabled(buddy->ui, enable_settings);
        if (err == ESP_OK) {
            buddy->settings_input_enabled = enable_settings;
        } else {
            note_error(buddy, err);
        }
    }
    const bool enable_flow = main_awake && !buddy->settings_drawer_active;
    if (buddy->page_flow_enabled != enable_flow) {
        const esp_err_t err = gsp_buddy_pages_set_enabled(buddy->ui, enable_flow);
        if (err == ESP_OK) {
            buddy->page_flow_enabled = enable_flow;
        } else {
            note_error(buddy, err);
        }
    }
}

/* Effective layer visibility = the latest logical state AND awake. Sleep hides
 * every interactive layer and raises the pure-black sleep layer; cached wants
 * let the AI key restore the correct layer immediately on wake. */
static void apply_screen_layers(struct app_buddy *buddy)
{
    const bool awake = !buddy->screen_asleep;
    /* A main-page overlay (waiting/pairing/prompt/result) must not reveal an
     * open settings sheet through its transparent background. Close it
     * immediately when the logical main page goes away; sleep keeps it for
     * wake. */
    if (!buddy->want_main && buddy->settings_drawer_active) {
        const esp_err_t close_err = esp_gsp_drawer_close(
                                        buddy->ui, GSP_BUDDY_OBJ_KEY_SETTINGS_DRAWER, false);
        if (close_err != ESP_OK) {
            note_error(buddy, close_err);
        }
    }
    apply_visibility(buddy, &buddy->shown_sleep, buddy->screen_asleep,
                     gsp_buddy_sleep_layer_set_visible);
    apply_visibility(buddy, &buddy->shown_main, buddy->want_main && awake,
                     gsp_buddy_main_layer_set_visible);
    apply_visibility(buddy, &buddy->shown_waiting, buddy->want_waiting && awake,
                     gsp_buddy_waiting_layer_set_visible);
    apply_visibility(buddy, &buddy->shown_pairing, buddy->want_pairing && awake,
                     gsp_buddy_pairing_layer_set_visible);
    apply_visibility(buddy, &buddy->shown_prompt, buddy->want_prompt && awake,
                     gsp_buddy_prompt_layer_set_visible);
    apply_visibility(buddy, &buddy->shown_result, buddy->want_result && awake,
                     gsp_buddy_result_layer_set_visible);
    buddy->main_visible = buddy->want_main && awake;
    buddy->prompt_interactive = buddy->want_prompt && awake;
    apply_interaction_gates(buddy);
}

static uint8_t clamp_brightness_event(uint32_t value)
{
    if (value < SETTINGS_BRIGHTNESS_MIN) {
        return SETTINGS_BRIGHTNESS_MIN;
    }
    if (value > SETTINGS_BRIGHTNESS_MAX) {
        return SETTINGS_BRIGHTNESS_MAX;
    }
    return (uint8_t)value;
}

static void apply_brightness_label(struct app_buddy *buddy)
{
    char text[8];
    (void)snprintf(text, sizeof(text), "%u%%", (unsigned)buddy->settings.brightness);
    apply_text(buddy, buddy->brightness_label_text, sizeof(buddy->brightness_label_text),
               text, gsp_buddy_brightness_value_set_text);
}

static void handle_brightness_event(struct app_buddy *buddy, uint32_t value, bool commit)
{
    buddy->settings.brightness = clamp_brightness_event(value);
    apply_brightness_label(buddy);
    if (commit) {
        if (buddy->settings_listener.brightness_commit != NULL) {
            buddy->settings_listener.brightness_commit(buddy->settings_listener.ctx,
                                                       buddy->settings.brightness);
        }
    } else if (buddy->settings_listener.brightness_preview != NULL) {
        buddy->settings_listener.brightness_preview(buddy->settings_listener.ctx,
                                                    buddy->settings.brightness);
    }
}

static void handle_haptic_switch_event(struct app_buddy *buddy)
{
    bool checked = buddy->settings.haptics;
    const esp_err_t err = gsp_buddy_haptic_switch_get_checked(buddy->ui, &checked);
    if (err != ESP_OK) {
        note_error(buddy, err);
        return;
    }
    buddy->settings.haptics = checked;
    if (buddy->settings_listener.haptics_changed != NULL) {
        buddy->settings_listener.haptics_changed(buddy->settings_listener.ctx, checked);
    }
}

static void handle_sound_switch_event(struct app_buddy *buddy)
{
    bool checked = buddy->settings.sound;
    const esp_err_t err = gsp_buddy_sound_switch_get_checked(buddy->ui, &checked);
    if (err != ESP_OK) {
        note_error(buddy, err);
        return;
    }
    buddy->settings.sound = checked;
    if (buddy->settings_listener.sound_changed != NULL) {
        buddy->settings_listener.sound_changed(buddy->settings_listener.ctx, checked);
    }
}

/* Drawer component events arrive after driver updates. Treat any non-idle or
 * open state as active so PageFlow stays disabled until the sheet is fully
 * closed again. */
static void on_component_event(esp_gsp_handle_t ui, const esp_gsp_component_event_t *event,
                               void *ctx)
{
    (void)ui;
    struct app_buddy *buddy = ctx;
    if (buddy == NULL || event == NULL || event->key != GSP_BUDDY_OBJ_KEY_SETTINGS_DRAWER) {
        return;
    }
    const bool active = event->state.value != 0U || event->state.target != 0U ||
                        event->state.dragging || event->state.settling;
    if (buddy->settings_drawer_active == active) {
        return;
    }
    buddy->settings_drawer_active = active;
    apply_interaction_gates(buddy);
}

static void format_compact(uint64_t value, char *out, size_t cap)
{
    if (value < 1000ULL) {
        (void)snprintf(out, cap, "%llu", (unsigned long long)value);
    } else if (value < 10000ULL) {
        (void)snprintf(out, cap, "%.2fK", (double)value / 1000.0);
    } else if (value < 100000ULL) {
        (void)snprintf(out, cap, "%.1fK", (double)value / 1000.0);
    } else if (value < 1000000ULL) {
        (void)snprintf(out, cap, "%.0fK", (double)value / 1000.0);
    } else if (value < 10000000ULL) {
        (void)snprintf(out, cap, "%.2fM", (double)value / 1000000.0);
    } else if (value < 100000000ULL) {
        (void)snprintf(out, cap, "%.1fM", (double)value / 1000000.0);
    } else if (value < 1000000000ULL) {
        (void)snprintf(out, cap, "%.0fM", (double)value / 1000000.0);
    } else if (value < 10000000000ULL) {
        (void)snprintf(out, cap, "%.2fB", (double)value / 1000000000.0);
    } else {
        (void)snprintf(out, cap, "%.1fB", (double)value / 1000000000.0);
    }
}

static void format_clock(bool has_time, int64_t local_epoch, char *out, size_t cap)
{
    if (!has_time) {
        (void)snprintf(out, cap, "--:--");
        return;
    }
    int64_t seconds = local_epoch % 86400;
    if (seconds < 0) {
        seconds += 86400;
    }
    (void)snprintf(out, cap, "%02d:%02d", (int)(seconds / 3600), (int)((seconds % 3600) / 60));
}

static const buddy_visibility_setter_t STATE_SETTERS[BUDDY_STATE_COUNT] = {
    gsp_buddy_state_working_set_visible,
    gsp_buddy_state_idle_set_visible,
    gsp_buddy_state_waiting_set_visible,
    gsp_buddy_state_standby_set_visible,
};

static void apply_state_word(struct app_buddy *buddy, buddy_state_kind_t kind)
{
    for (size_t i = 0; i < BUDDY_STATE_COUNT; ++i) {
        apply_visibility(buddy, &buddy->shown_state[i], i == (size_t)kind, STATE_SETTERS[i]);
    }
}

static void apply_clocks(struct app_buddy *buddy, const char *text)
{
    if (strcmp(buddy->clock_text, text) == 0) {
        return;
    }
    const buddy_text_setter_t setters[] = {
        gsp_buddy_main_clock_set_text,
        gsp_buddy_wait_clock_set_text,
        gsp_buddy_pair_clock_set_text,
        gsp_buddy_prompt_clock_set_text,
        gsp_buddy_result_clock_set_text,
    };
    for (size_t i = 0; i < sizeof(setters) / sizeof(setters[0]); ++i) {
        const esp_err_t err = setters[i](buddy->ui, text);
        if (err != ESP_OK) {
            note_error(buddy, err);
            return;
        }
    }
    copy_utf8(buddy->clock_text, sizeof(buddy->clock_text), text);
}

static void apply_page_controls(struct app_buddy *buddy)
{
    const bool has_prev = buddy->current_page > 0U;
    const bool has_next = buddy->current_page + 1U < APP_BUDDY_PAGE_COUNT;
    apply_visibility(buddy, &buddy->shown_page_prev_btn, has_prev,
                     gsp_buddy_page_prev_btn_set_visible);
    apply_visibility(buddy, &buddy->shown_page_prev_off, !has_prev,
                     gsp_buddy_page_prev_off_set_visible);
    apply_visibility(buddy, &buddy->shown_page_next_btn, has_next,
                     gsp_buddy_page_next_btn_set_visible);
    apply_visibility(buddy, &buddy->shown_page_next_off, !has_next,
                     gsp_buddy_page_next_off_set_visible);
    char indicator[PAGE_INDICATOR_CACHE_BYTES];
    (void)snprintf(indicator, sizeof(indicator), "%u / %u",
                   (unsigned)(buddy->current_page + 1U), (unsigned)APP_BUDDY_PAGE_COUNT);
    apply_text(buddy, buddy->page_indicator_text, sizeof(buddy->page_indicator_text), indicator,
               gsp_buddy_page_indicator_set_text);
}

static void sync_page_from_ui(struct app_buddy *buddy)
{
    uint16_t page = 0;
    if (esp_gsp_page_flow_get_page(buddy->ui, GSP_BUDDY_OBJ_KEY_PAGES, &page) == ESP_GSP_OK &&
            page < APP_BUDDY_PAGE_COUNT) {
        buddy->current_page = (uint8_t)page;
    }
}

static void request_page(struct app_buddy *buddy, uint8_t page)
{
    if (page >= APP_BUDDY_PAGE_COUNT || page == buddy->current_page) {
        return;
    }
    const esp_err_t err = esp_gsp_page_flow_set_page(buddy->ui, GSP_BUDDY_OBJ_KEY_PAGES, page, false);
    if (err == ESP_OK) {
        buddy->current_page = page;
        apply_page_controls(buddy);
    } else {
        note_error(buddy, err);
    }
}

static void set_prompt_texts(struct app_buddy *buddy, const app_buddy_state_t *state)
{
    const char *tool = state->prompt_tool && state->prompt_tool[0] ? state->prompt_tool : "tool";
    const char *hint = state->prompt_hint && state->prompt_hint[0] ? state->prompt_hint :
                       "Permission details will appear here.";
    apply_text(buddy, buddy->prompt_tool, sizeof(buddy->prompt_tool), tool,
               gsp_buddy_prompt_tool_set_text);
    apply_text(buddy, buddy->prompt_body, sizeof(buddy->prompt_body), hint,
               gsp_buddy_prompt_body_set_text);
}

static const char *state_fallback_message(buddy_state_kind_t kind)
{
    switch (kind) {
    case BUDDY_STATE_WORKING:
        return "智能体正在处理你的请求。";
    case BUDDY_STATE_WAITING:
        return "有一个操作等待你的审批。";
    case BUDDY_STATE_IDLE:
        return "一切安静，等待你的下一个想法。";
    case BUDDY_STATE_STANDBY:
    default:
        return "电脑端状态已停止更新。";
    }
}

static void waiting_copy(const app_buddy_state_t *state, const char **title, const char **hint,
                         const char **pill)
{
    if (state->link == APP_BUDDY_LINK_PAIRING) {
        *title = "准备配对";
        *hint = "正在准备蓝牙配对码，请稍候。";
        *pill = "正在准备配对";
    } else if (state->link == APP_BUDDY_LINK_CONNECTING) {
        *title = "正在连接";
        *hint = "正在完成蓝牙安全连接，请稍候。";
        *pill = "正在连接";
    } else if (state->link == APP_BUDDY_LINK_CONNECTED) {
        *title = "已连接";
        *hint = "正在等待电脑发送状态数据…";
        *pill = "已连接";
    } else if (state->link == APP_BUDDY_LINK_UNAVAILABLE) {
        *title = "蓝牙不可用";
        *hint = "蓝牙启动失败，请重启设备后重试。";
        *pill = "蓝牙不可用";
    } else {
        *title = "等待连接";
        *hint = "打开 DSH 的 ESP Buddy 插件，\n选择 DeepSeek-Mosaico。";
        *pill = "正在广播";
    }
}

static void show_result_now(struct app_buddy *buddy, app_buddy_decision_t decision)
{
    buddy->resolved_active = true;
    buddy->prompt_interactive = false;
    buddy->pending_action = true;
    buddy->pending_decision = decision;
    copy_utf8(buddy->pending_prompt_id, sizeof(buddy->pending_prompt_id),
              buddy->active_prompt_id);
    buddy->result_ticks = RESULT_TICKS;
    buddy->result_allow = decision == APP_BUDDY_DECISION_ALLOW_ONCE;
    buddy->want_prompt = false;
    buddy->want_main = false;
    buddy->want_result = true;

    apply_text(buddy, buddy->result_title_text, sizeof(buddy->result_title_text),
               buddy->result_allow ? "已允许一次" : "已拒绝", gsp_buddy_result_title_set_text);
    apply_screen_layers(buddy);
    apply_visibility(buddy, &buddy->shown_result_ring_allow, buddy->result_allow,
                     gsp_buddy_result_ring_allow_set_visible);
    apply_visibility(buddy, &buddy->shown_result_ring_deny, !buddy->result_allow,
                     gsp_buddy_result_ring_deny_set_visible);
}

static void on_ui_event(esp_gsp_handle_t ui, const esp_gsp_event_t *event, void *ctx)
{
    (void)ui;
    struct app_buddy *buddy = ctx;
    if (!buddy || !event) {
        return;
    }
    if (gsp_buddy_event_is_brightness_preview(event)) {
        handle_brightness_event(buddy, event->arg, false);
        return;
    }
    if (gsp_buddy_event_is_brightness_commit(event)) {
        handle_brightness_event(buddy, event->arg, true);
        return;
    }
    if (gsp_buddy_event_is_haptic_switch_changed(event)) {
        handle_haptic_switch_event(buddy);
        return;
    }
    if (gsp_buddy_event_is_sound_switch_changed(event)) {
        handle_sound_switch_event(buddy);
        return;
    }
    if (gsp_buddy_event_is_page_prev(event)) {
        if (buddy->main_visible && !buddy->settings_drawer_active && buddy->current_page > 0U) {
            request_page(buddy, buddy->current_page - 1U);
        }
        return;
    }
    if (gsp_buddy_event_is_page_next(event)) {
        if (buddy->main_visible && !buddy->settings_drawer_active &&
                buddy->current_page + 1U < APP_BUDDY_PAGE_COUNT) {
            request_page(buddy, buddy->current_page + 1U);
        }
        return;
    }
    if (!buddy->prompt_interactive || buddy->resolved_active) {
        return;
    }
    if (gsp_buddy_event_is_allow_once(event)) {
        show_result_now(buddy, APP_BUDDY_DECISION_ALLOW_ONCE);
    } else if (gsp_buddy_event_is_deny_once(event)) {
        show_result_now(buddy, APP_BUDDY_DECISION_DENY);
    }
}

void app_buddy_apply(app_buddy_handle_t handle, const app_buddy_state_t *state)
{
    struct app_buddy *buddy = handle;
    if (!buddy) {
        return;
    }
    app_buddy_state_t offline = {0};
    if (!state) {
        offline.link = APP_BUDDY_LINK_UNAVAILABLE;
        state = &offline;
    }

    sync_page_from_ui(buddy);

    const bool connected = state->link == APP_BUDDY_LINK_CONNECTED;
    const bool has_state = connected && state->has_state;
    const bool has_passkey = state->link == APP_BUDDY_LINK_PAIRING && state->has_passkey &&
                             state->passkey <= 999999U;
    const bool pairing_visible = state->link == APP_BUDDY_LINK_PAIRING && has_passkey;
    const bool waiting_visible = !pairing_visible &&
                                 (state->link != APP_BUDDY_LINK_CONNECTED || !state->has_state);

    if (!connected) {
        buddy->resolved_active = false;
        buddy->prompt_interactive = false;
        buddy->result_ticks = 0;
        buddy->pending_action = false;
        buddy->pending_prompt_id[0] = '\0';
    }

    /* Prompt lifecycle: a new prompt id cancels a confirmation from the
     * previous prompt; a stale or cleared prompt cannot be answered. */
    const bool has_prompt = has_state && state->live && state->prompt_active &&
                            state->prompt_id && state->prompt_id[0];
    if (has_prompt) {
        if (!buddy->prompt_known || strcmp(buddy->active_prompt_id, state->prompt_id) != 0) {
            buddy->prompt_known = true;
            copy_utf8(buddy->active_prompt_id, sizeof(buddy->active_prompt_id), state->prompt_id);
            buddy->resolved_active = false;
            buddy->result_ticks = 0;
        }
        set_prompt_texts(buddy, state);
    } else {
        buddy->prompt_known = false;
        buddy->active_prompt_id[0] = '\0';
        buddy->resolved_active = false;
    }
    /* A tap belongs to the prompt that was visible when it happened. Never
     * deliver it to a different prompt after a clear, replace, stale update
     * or disconnect. */
    if (buddy->pending_action &&
            (!has_prompt || strcmp(buddy->active_prompt_id, buddy->pending_prompt_id) != 0)) {
        buddy->pending_action = false;
        buddy->pending_prompt_id[0] = '\0';
    }
    if (buddy->result_ticks > 0U) {
        --buddy->result_ticks;
    }
    const bool prompt_visible = has_prompt && !buddy->resolved_active;
    const bool result_visible = buddy->result_ticks > 0U && !prompt_visible;
    const bool main_visible = connected && has_state && !waiting_visible && !pairing_visible &&
                              !prompt_visible && !result_visible;
    buddy->want_main = main_visible;
    buddy->want_waiting = waiting_visible;
    buddy->want_pairing = pairing_visible;
    buddy->want_prompt = prompt_visible;
    buddy->want_result = result_visible;

    /* Overlay layers and the main page group. */
    apply_screen_layers(buddy);

    /* State word, bond/sync indicators and result glyph selection. */
    buddy_state_kind_t state_kind = BUDDY_STATE_STANDBY;
    if (connected && state->has_state) {
        if (!state->live) {
            state_kind = BUDDY_STATE_STANDBY;
        } else if (state->waiting > 0U || has_prompt) {
            state_kind = BUDDY_STATE_WAITING;
        } else if (state->running > 0U) {
            state_kind = BUDDY_STATE_WORKING;
        } else {
            state_kind = BUDDY_STATE_IDLE;
        }
    }
    apply_state_word(buddy, state_kind);
    apply_visibility(buddy, &buddy->shown_bond_yes, state->bonded, gsp_buddy_bond_yes_set_visible);
    apply_visibility(buddy, &buddy->shown_bond_no, !state->bonded, gsp_buddy_bond_no_set_visible);
    apply_visibility(buddy, &buddy->shown_sync_yes, state->has_time,
                     gsp_buddy_sync_yes_set_visible);
    apply_visibility(buddy, &buddy->shown_sync_no, !state->has_time,
                     gsp_buddy_sync_no_set_visible);
    apply_visibility(buddy, &buddy->shown_result_ring_allow, result_visible && buddy->result_allow,
                     gsp_buddy_result_ring_allow_set_visible);
    apply_visibility(buddy, &buddy->shown_result_ring_deny, result_visible && !buddy->result_allow,
                     gsp_buddy_result_ring_deny_set_visible);
    apply_visibility(buddy, &buddy->shown_sim, state->simulated, gsp_buddy_sim_badge_set_visible);

    /* Text and values. Most remain hidden on other pages, but applying them
     * here keeps the page caches coherent and lets GSP coalesce unchanged text. */
    char clock[8];
    format_clock(state->has_time, state->local_epoch, clock, sizeof(clock));
    apply_clocks(buddy, clock);

    /* Battery is device-local hardware state, separate from the BLE snapshot.
     * Topbar shows percent normally, "充电 NN%" while current is positive,
     * and "低电 NN%" below 20% on battery power. No sound is attached to it. */
    const unsigned battery_percent = state->battery_percent > 100U ?
                                     100U : state->battery_percent;
    const bool battery_charging = state->battery_valid && state->battery_charging;
    const bool battery_low = state->battery_valid && !battery_charging &&
                             battery_percent <= BATTERY_LOW_PERCENT;
    char battery_value[8];
    char battery_charging_text[24];
    char battery_low_text[24];
    if (state->battery_valid) {
        (void)snprintf(battery_value, sizeof(battery_value), "%u%%", battery_percent);
        (void)snprintf(battery_charging_text, sizeof(battery_charging_text), "充电 %u%%",
                       battery_percent);
        (void)snprintf(battery_low_text, sizeof(battery_low_text), "低电 %u%%",
                       battery_percent);
    } else {
        (void)snprintf(battery_value, sizeof(battery_value), "--");
        battery_charging_text[0] = '\0';
        battery_low_text[0] = '\0';
    }
    apply_text(buddy, buddy->battery_value_text, sizeof(buddy->battery_value_text),
               battery_value, gsp_buddy_battery_value_set_text);
    apply_text(buddy, buddy->battery_charging_text, sizeof(buddy->battery_charging_text),
               battery_charging_text, gsp_buddy_battery_charging_set_text);
    apply_text(buddy, buddy->battery_low_text, sizeof(buddy->battery_low_text),
               battery_low_text, gsp_buddy_battery_low_set_text);
    apply_visibility(buddy, &buddy->shown_battery_value, !battery_charging && !battery_low,
                     gsp_buddy_battery_value_set_visible);
    apply_visibility(buddy, &buddy->shown_battery_charging, battery_charging,
                     gsp_buddy_battery_charging_set_visible);
    apply_visibility(buddy, &buddy->shown_battery_low, battery_low,
                     gsp_buddy_battery_low_set_visible);

    const char *message = state->message;
    if (!has_state || !message || !message[0]) {
        message = has_state ? state_fallback_message(state_kind) : "正在等待电脑发送状态数据…";
    }
    apply_text(buddy, buddy->message, sizeof(buddy->message), message,
               gsp_buddy_message_value_set_text);

    char tmp[32];
    char usage_counts[96];
    if (has_state) {
        (void)snprintf(tmp, sizeof(tmp), "%u", (unsigned)state->total);
        apply_text(buddy, buddy->count_total_text, sizeof(buddy->count_total_text), tmp,
                   gsp_buddy_count_sessions_value_set_text);
        (void)snprintf(tmp, sizeof(tmp), "%u", (unsigned)state->running);
        apply_text(buddy, buddy->count_running_text, sizeof(buddy->count_running_text), tmp,
                   gsp_buddy_count_running_value_set_text);
        (void)snprintf(tmp, sizeof(tmp), "%u", (unsigned)state->waiting);
        apply_text(buddy, buddy->count_waiting_text, sizeof(buddy->count_waiting_text), tmp,
                   gsp_buddy_count_waiting_value_set_text);
        (void)snprintf(usage_counts, sizeof(usage_counts), "会话 %u · 运行中 %u · 待审批 %u",
                       (unsigned)state->total, (unsigned)state->running,
                       (unsigned)state->waiting);
        format_compact(state->tokens, tmp, sizeof(tmp));
    } else {
        apply_text(buddy, buddy->count_total_text, sizeof(buddy->count_total_text), "—",
                   gsp_buddy_count_sessions_value_set_text);
        apply_text(buddy, buddy->count_running_text, sizeof(buddy->count_running_text), "—",
                   gsp_buddy_count_running_value_set_text);
        apply_text(buddy, buddy->count_waiting_text, sizeof(buddy->count_waiting_text), "—",
                   gsp_buddy_count_waiting_value_set_text);
        (void)snprintf(usage_counts, sizeof(usage_counts), "会话 — · 运行中 — · 待审批 —");
        (void)snprintf(tmp, sizeof(tmp), "—");
    }
    apply_text(buddy, buddy->usage_counts_text, sizeof(buddy->usage_counts_text), usage_counts,
               gsp_buddy_usage_counts_set_text);
    apply_text(buddy, buddy->tokens_text, sizeof(buddy->tokens_text), tmp,
               gsp_buddy_tokens_value_set_text);
    apply_text(buddy, buddy->foot_tokens_text, sizeof(buddy->foot_tokens_text), tmp,
               gsp_buddy_foot_tokens_value_set_text);

    const char *entry_text = "暂无会话动态";
    if (has_state && state->entry_count > 0U && state->entries[0] && state->entries[0][0]) {
        entry_text = state->entries[0];
    }
    apply_text(buddy, buddy->entry_text, sizeof(buddy->entry_text), entry_text,
               gsp_buddy_entry_0_set_text);

    int32_t bar_percent = 0;
    if (has_state && state->has_context && state->context_window > 0U) {
        double pct = (double)state->context_value * 100.0 / (double)state->context_window;
        if (pct > 9999.0) {
            pct = 9999.0;
        }
        const int32_t percent = (int32_t)(pct + 0.5);
        bar_percent = percent > 100 ? 100 : percent;
        char pct_text[16];
        (void)snprintf(pct_text, sizeof(pct_text), "%d%%", (int)percent);
        char used_text[24];
        char window_text[24];
        format_compact(state->context_value, used_text, sizeof(used_text));
        format_compact(state->context_window, window_text, sizeof(window_text));
        apply_text(buddy, buddy->context_pct_text, sizeof(buddy->context_pct_text), pct_text,
                   gsp_buddy_context_pct_set_text);
        apply_text(buddy, buddy->context_used_text, sizeof(buddy->context_used_text), used_text,
                   gsp_buddy_context_used_value_set_text);
        apply_text(buddy, buddy->context_window_text, sizeof(buddy->context_window_text),
                   window_text, gsp_buddy_context_window_value_set_text);
        apply_text(buddy, buddy->foot_context_text, sizeof(buddy->foot_context_text), pct_text,
                   gsp_buddy_foot_context_value_set_text);
    } else {
        apply_text(buddy, buddy->context_pct_text, sizeof(buddy->context_pct_text), "--",
                   gsp_buddy_context_pct_set_text);
        apply_text(buddy, buddy->context_used_text, sizeof(buddy->context_used_text), "--",
                   gsp_buddy_context_used_value_set_text);
        apply_text(buddy, buddy->context_window_text, sizeof(buddy->context_window_text), "--",
                   gsp_buddy_context_window_value_set_text);
        apply_text(buddy, buddy->foot_context_text, sizeof(buddy->foot_context_text), "--",
                   gsp_buddy_foot_context_value_set_text);
    }
    if (!buddy->ui_ready || buddy->context_bar_percent != bar_percent) {
        const esp_err_t bar_err = gsp_buddy_context_bar_set_value(buddy->ui, bar_percent);
        if (bar_err == ESP_OK) {
            buddy->context_bar_percent = bar_percent;
        } else {
            note_error(buddy, bar_err);
        }
    }

    /* Waiting / pairing copy. */
    const char *wait_title = "等待连接";
    const char *wait_hint = "";
    const char *wait_pill = "正在广播";
    waiting_copy(state, &wait_title, &wait_hint, &wait_pill);
    apply_text(buddy, buddy->wait_title_text, sizeof(buddy->wait_title_text), wait_title,
               gsp_buddy_wait_title_set_text);
    apply_text(buddy, buddy->wait_hint_text, sizeof(buddy->wait_hint_text), wait_hint,
               gsp_buddy_wait_hint_set_text);
    apply_text(buddy, buddy->wait_pill_text, sizeof(buddy->wait_pill_text), wait_pill,
               gsp_buddy_wait_pill_text_set_text);

    if (has_passkey) {
        char code[PASSKEY_CACHE_BYTES];
        (void)snprintf(code, sizeof(code), "%03u %03u",
                       (unsigned)((state->passkey / 1000U) % 1000U),
                       (unsigned)(state->passkey % 1000U));
        apply_text(buddy, buddy->passkey_text, sizeof(buddy->passkey_text), code,
                   gsp_buddy_passkey_value_set_text);
    }

    if (result_visible) {
        apply_text(buddy, buddy->result_title_text, sizeof(buddy->result_title_text),
                   buddy->result_allow ? "已允许一次" : "已拒绝",
                   gsp_buddy_result_title_set_text);
    }

    apply_page_controls(buddy);
    buddy->ui_ready = true;
}

void app_buddy_set_screen_asleep(app_buddy_handle_t handle, bool asleep)
{
    struct app_buddy *buddy = handle;
    if (!buddy || buddy->screen_asleep == asleep) {
        return;
    }
    buddy->screen_asleep = asleep;
    apply_screen_layers(buddy);
}

bool app_buddy_screen_asleep(app_buddy_handle_t handle)
{
    return handle != NULL && handle->screen_asleep;
}

void app_buddy_set_settings(app_buddy_handle_t handle, const app_buddy_settings_t *settings)
{
    struct app_buddy *buddy = handle;
    if (buddy == NULL || settings == NULL) {
        return;
    }
    app_buddy_settings_t next = *settings;
    next.brightness = clamp_brightness_event(next.brightness);
    buddy->settings = next;
    apply_brightness_label(buddy);
    note_error(buddy, gsp_buddy_brightness_slider_set_value(buddy->ui, next.brightness));
    note_error(buddy, gsp_buddy_haptic_switch_set_checked(buddy->ui, next.haptics));
    note_error(buddy, gsp_buddy_sound_switch_set_checked(buddy->ui, next.sound));
}

void app_buddy_set_settings_listener(app_buddy_handle_t handle,
                                     const app_buddy_settings_listener_t *listener)
{
    if (handle == NULL) {
        return;
    }
    if (listener != NULL) {
        handle->settings_listener = *listener;
    } else {
        memset(&handle->settings_listener, 0, sizeof(handle->settings_listener));
    }
}

bool app_buddy_take_action(app_buddy_handle_t handle, app_buddy_action_t *out_action)
{
    struct app_buddy *buddy = handle;
    if (!buddy || !out_action || !buddy->pending_action) {
        return false;
    }
    out_action->decision = buddy->pending_decision;
    out_action->prompt_id = buddy->pending_prompt_id;
    buddy->pending_action = false;
    return true;
}

bool app_buddy_reopen_prompt(app_buddy_handle_t handle, const char *prompt_id)
{
    struct app_buddy *buddy = handle;
    if (!buddy || !prompt_id || !buddy->prompt_known || !buddy->resolved_active) {
        return false;
    }
    if (strcmp(buddy->active_prompt_id, prompt_id) != 0) {
        return false;
    }
    buddy->resolved_active = false;
    buddy->pending_action = false;
    buddy->pending_prompt_id[0] = '\0';
    buddy->result_ticks = 0;
    return true;
}

esp_gsp_err_t app_buddy_create(esp_gsp_handle_t ui, app_buddy_handle_t *out_handle)
{
    if (!out_handle) {
        return ESP_GSP_ERR_INVALID_ARG;
    }
    *out_handle = NULL;
    if (!ui) {
        return ESP_GSP_ERR_INVALID_ARG;
    }
    struct app_buddy *buddy = calloc(1, sizeof(*buddy));
    if (!buddy) {
        return ESP_GSP_ERR_NO_MEM;
    }
    buddy->ui = ui;
    buddy->last_error = ESP_OK;
    buddy->settings = (app_buddy_settings_t) {
        .brightness = SETTINGS_BRIGHTNESS_DEFAULT,
        .haptics = true,
        .sound = true,
    };
    /* The generated scene starts with Drawer and PageFlow enabled. Seed the
     * gate caches from that so a first apply while asleep/waiting actually
     * issues the disable command instead of treating it as a no-op. */
    buddy->settings_input_enabled = true;
    buddy->page_flow_enabled = true;
    esp_gsp_err_t err = esp_gsp_on_event(ui, on_ui_event, buddy);
    if (err != ESP_GSP_OK) {
        free(buddy);
        return err;
    }
    err = esp_gsp_on_component_event(ui, on_component_event, buddy);
    if (err != ESP_GSP_OK) {
        (void)esp_gsp_on_event(ui, NULL, NULL);
        free(buddy);
        return err;
    }
    *out_handle = buddy;
    return ESP_GSP_OK;
}

esp_gsp_err_t app_buddy_destroy(app_buddy_handle_t *handle)
{
    if (!handle) {
        return ESP_GSP_ERR_INVALID_ARG;
    }
    struct app_buddy *buddy = *handle;
    if (!buddy) {
        return ESP_GSP_OK;
    }
    esp_gsp_err_t err = esp_gsp_on_event(buddy->ui, NULL, NULL);
    if (err != ESP_GSP_OK) {
        return err;
    }
    err = esp_gsp_on_component_event(buddy->ui, NULL, NULL);
    if (err != ESP_GSP_OK) {
        return err;
    }
    free(buddy);
    *handle = NULL;
    return ESP_GSP_OK;
}
