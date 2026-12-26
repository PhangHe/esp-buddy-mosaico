// SPDX-License-Identifier: Apache-2.0
/* Host preview backend for ESP Buddy.
 *
 * The real BLE transport only exists on the device. This backend runs the same
 * app_buddy controller and GSP scene with a deterministic simulated Buddy host
 * so layout, Chinese text, pairing, approval and reconnection can be reviewed
 * on a PC. Simulated data is labelled with the SIM badge in the UI.
 */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "app_buddy.h"
#include "gsp_sim_bridge.h"

#define DEMO_TICK_MS 100U
#define DEMO_PROMPT_FIRST_TICKS 25U
#define DEMO_PROMPT_GAP_TICKS 30U
#define DEMO_PROMPT_CLEAR_TICKS 12U
#define DEMO_CONNECTED_TICKS 420U
#define DEMO_ADVERTISING_TICKS 20U
#define DEMO_PAIRING_TICKS 30U
#define DEMO_CONNECTING_TICKS 8U
#define DEMO_RECONNECT_SETTLE_TICKS 3U
#define DEMO_PROMPT_TAIL_RESERVE 14U
#define DEMO_PROMPT_COUNT 4U
#define DEMO_TZ_OFFSET_SECONDS (8 * 3600)

typedef enum {
    DEMO_LINK_ADVERTISING = 0,
    DEMO_LINK_PAIRING,
    DEMO_LINK_CONNECTING,
    DEMO_LINK_CONNECTED,
} demo_link_t;

typedef enum {
    DEMO_PROMPT_NONE = 0,
    DEMO_PROMPT_WAITING,
    DEMO_PROMPT_SENT,
} demo_prompt_t;

typedef struct {
    const char *tool;
    const char *hint;
    const char *message_waiting;
    const char *waiting_entry;
} demo_prompt_def_t;

static const demo_prompt_def_t s_prompts[DEMO_PROMPT_COUNT] = {
    {
        "shell",
        "代理需要运行 idf.py build 来验证 ESP-Mosaico 固件。\n\n是否允许本次命令执行？",
        "有一个操作正在等待你的批准。",
        "等待审批：运行 shell 命令",
    },
    {
        "edit_file",
        "The agent wants to refine the approval card layout and rebuild the "
        "simulator preview.\n\nAllow this edit once?",
        "An agent needs your approval to continue.",
        "Waiting for approval: edit_file",
    },
    {
        "shell",
        "代理请求读取当前工程的构建日志，并检查 BLE 传输组件的编译警告与内存占用情况。"
        "\n\n操作将会读取以下文件：\n- build/log/latest.txt\n- build/size/size.json"
        "\n\n如果日志中包含敏感的设备标识或网络配置，代理只会在本机分析，不会写入仓库或上传到网络。"
        "\n\n是否允许本次读取？",
        "有一个请求需要你确认。",
        "等待审批：读取构建日志",
    },
    {
        "web_fetch",
        "The agent wants to read the ESP-Mosaico BLE documentation to verify "
        "the pairing flow.\n\nAllow this fetch once?",
        "An agent needs your approval to continue.",
        "Waiting for approval: web_fetch",
    },
};

static const char *const s_base_entries[3] = {
    "移植 ESP Buddy 到 ESP-Mosaico",
    "Port the BLE bridge to ESP32-S31",
    "Review the new GSP dashboard",
};

struct demo_state {
    app_buddy_handle_t controller;
    esp_gsp_handle_t ui;
    void *timer;
    uint32_t ticks;
    demo_link_t link;
    uint32_t link_ticks;
    uint32_t connected_ticks;
    uint32_t connected_round;
    uint32_t passkey;
    bool has_state;
    bool awaiting_first_state;
    demo_prompt_t prompt_phase;
    uint32_t prompt_serial;
    uint32_t active_prompt_index;
    uint32_t next_prompt_tick;
    uint32_t clear_prompt_tick;
    bool last_allow;
    uint32_t last_decided_prompt;
    bool have_decision;
    uint32_t allow_count;
    uint32_t deny_count;
    uint32_t reconnects;
    bool force_stale;
    bool force_context_over;
    bool battery_valid;
    uint8_t battery_percent;
    bool battery_charging;
    bool start_asleep;
    bool suppress_prompts;
};

static struct demo_state s_demo;

static void host_brightness_preview(void *ctx, uint8_t percent)
{
    (void)ctx;
    fprintf(stderr, "buddy_host: brightness preview=%u\n", (unsigned)percent);
}

static void host_brightness_commit(void *ctx, uint8_t percent)
{
    (void)ctx;
    fprintf(stderr, "buddy_host: brightness commit=%u\n", (unsigned)percent);
}

static void host_haptics_changed(void *ctx, bool enabled)
{
    (void)ctx;
    fprintf(stderr, "buddy_host: haptics=%s\n", enabled ? "on" : "off");
}

static void host_sound_changed(void *ctx, bool enabled)
{
    (void)ctx;
    fprintf(stderr, "buddy_host: sound=%s\n", enabled ? "on" : "off");
}

static const app_buddy_settings_listener_t s_host_settings_listener = {
    .brightness_preview = host_brightness_preview,
    .brightness_commit = host_brightness_commit,
    .haptics_changed = host_haptics_changed,
    .sound_changed = host_sound_changed,
};

static uint32_t next_passkey(uint32_t round)
{
    /* Keep every round inside the six-digit display range. */
    return 428913U + (round * 1371U) % 500000U;
}

static void enter_connected(struct demo_state *demo, bool settled)
{
    demo->link = DEMO_LINK_CONNECTED;
    demo->link_ticks = 0;
    demo->connected_ticks = 0;
    demo->has_state = settled;
    demo->awaiting_first_state = !settled;
    demo->prompt_phase = DEMO_PROMPT_NONE;
    demo->have_decision = false;
    demo->next_prompt_tick = DEMO_PROMPT_FIRST_TICKS;
}

static void maybe_activate_prompt(struct demo_state *demo)
{
    if (demo->suppress_prompts || demo->prompt_phase != DEMO_PROMPT_NONE ||
            demo->connected_ticks < demo->next_prompt_tick ||
            demo->connected_ticks + DEMO_PROMPT_TAIL_RESERVE >= DEMO_CONNECTED_TICKS) {
        return;
    }
    demo->prompt_phase = DEMO_PROMPT_WAITING;
    demo->active_prompt_index = demo->prompt_serial % DEMO_PROMPT_COUNT;
    demo->have_decision = false;
}

static void advance_link(struct demo_state *demo)
{
    ++demo->link_ticks;
    switch (demo->link) {
    case DEMO_LINK_CONNECTED:
        ++demo->connected_ticks;
        if (demo->awaiting_first_state && demo->connected_ticks >= DEMO_RECONNECT_SETTLE_TICKS) {
            demo->awaiting_first_state = false;
            demo->has_state = true;
        }
        if (!demo->awaiting_first_state) {
            if (demo->prompt_phase == DEMO_PROMPT_SENT &&
                    demo->connected_ticks >= demo->clear_prompt_tick) {
                demo->prompt_phase = DEMO_PROMPT_NONE;
                ++demo->prompt_serial;
                demo->next_prompt_tick = demo->connected_ticks + DEMO_PROMPT_GAP_TICKS;
            }
            maybe_activate_prompt(demo);
            if (demo->connected_ticks >= DEMO_CONNECTED_TICKS) {
                if (demo->prompt_phase != DEMO_PROMPT_NONE) {
                    ++demo->prompt_serial;
                }
                demo->link = DEMO_LINK_ADVERTISING;
                demo->link_ticks = 0;
                demo->has_state = false;
                demo->awaiting_first_state = false;
                demo->prompt_phase = DEMO_PROMPT_NONE;
                demo->have_decision = false;
            }
        }
        break;
    case DEMO_LINK_ADVERTISING:
        if (demo->link_ticks >= DEMO_ADVERTISING_TICKS) {
            demo->link = DEMO_LINK_PAIRING;
            demo->link_ticks = 0;
            demo->connected_round++;
            demo->passkey = next_passkey(demo->connected_round);
        }
        break;
    case DEMO_LINK_PAIRING:
        if (demo->link_ticks >= DEMO_PAIRING_TICKS) {
            demo->link = DEMO_LINK_CONNECTING;
            demo->link_ticks = 0;
            demo->passkey = 0;
        }
        break;
    case DEMO_LINK_CONNECTING:
    default:
        if (demo->link_ticks >= DEMO_CONNECTING_TICKS) {
            demo->reconnects++;
            enter_connected(demo, false);
        }
        break;
    }
}

static void build_demo_state(const struct demo_state *demo, app_buddy_state_t *state,
                             char *message, size_t message_cap,
                             const char *entries[APP_BUDDY_ENTRY_ROWS],
                             char prompt_id[32], char decided_entry[64])
{
    memset(state, 0, sizeof(*state));
    state->simulated = true;
    state->has_time = true;
    state->local_epoch = (int64_t)time(NULL) + DEMO_TZ_OFFSET_SECONDS;
    state->battery_valid = demo->battery_valid;
    state->battery_percent = demo->battery_percent;
    state->battery_charging = demo->battery_charging;

    switch (demo->link) {
    case DEMO_LINK_PAIRING:
        state->link = APP_BUDDY_LINK_PAIRING;
        state->has_passkey = true;
        state->passkey = demo->passkey;
        return;
    case DEMO_LINK_ADVERTISING:
        state->link = APP_BUDDY_LINK_ADVERTISING;
        return;
    case DEMO_LINK_CONNECTING:
        state->link = APP_BUDDY_LINK_CONNECTING;
        return;
    case DEMO_LINK_CONNECTED:
    default:
        state->link = APP_BUDDY_LINK_CONNECTED;
        break;
    }

    if (!demo->has_state) {
        return;
    }

    const uint32_t prompt_index = demo->active_prompt_index % DEMO_PROMPT_COUNT;
    const demo_prompt_def_t *prompt = &s_prompts[prompt_index];
    const bool prompt_open = demo->prompt_phase != DEMO_PROMPT_NONE;
    const uint32_t total = 3U;
    const uint32_t running = 2U;
    const uint32_t waiting = prompt_open ? 1U : 0U;

    state->has_state = true;
    state->bonded = demo->link == DEMO_LINK_CONNECTED;
    state->live = !demo->force_stale;
    state->total = total;
    state->running = running;
    state->waiting = waiting;
    state->tokens = 1284560ULL + (uint64_t)demo->connected_round * 47000ULL +
                    (uint64_t)demo->connected_ticks * 13ULL;
    state->has_context = true;
    state->context_value = 92400ULL + (uint64_t)demo->connected_ticks * 27ULL;
    if (state->context_value > 168000ULL) {
        state->context_value = 168000ULL;
    }
    state->context_window = 200000ULL;
    if (demo->force_context_over) {
        state->context_value = 250000ULL;
    }

    size_t entry_count = 0U;
    decided_entry[0] = '\0';
    if (demo->have_decision && demo->last_decided_prompt == prompt_index) {
        (void)snprintf(decided_entry, 64, "%s：%s",
                       demo->last_allow ? "已批准" : "已拒绝", prompt->tool);
    }

    if (demo->prompt_phase == DEMO_PROMPT_WAITING ||
            demo->prompt_phase == DEMO_PROMPT_SENT) {
        if (demo->prompt_phase == DEMO_PROMPT_SENT) {
            (void)snprintf(message, message_cap, "Decision sent. Waiting for your computer...");
        } else {
            (void)snprintf(message, message_cap, "%s", prompt->message_waiting);
        }
        if (decided_entry[0]) {
            entries[entry_count++] = decided_entry;
        } else {
            entries[entry_count++] = (char *)prompt->waiting_entry;
        }
        entries[entry_count++] = (char *)s_base_entries[0];
        entries[entry_count++] = (char *)s_base_entries[1];
    } else {
        if (demo->have_decision) {
            (void)snprintf(message, message_cap, "%s",
                           demo->last_allow ? "Approval handled. The agent is continuing." :
                           "Request declined. The agent will adapt.");
        } else {
            (void)snprintf(message, message_cap, "Two agents are working on your request.");
        }
        entries[entry_count++] = (char *)s_base_entries[0];
        entries[entry_count++] = (char *)s_base_entries[1];
        entries[entry_count++] = (char *)s_base_entries[2];
        if (decided_entry[0]) {
            entries[entry_count++] = decided_entry;
        }
    }
    state->entry_count = entry_count;
    for (size_t i = 0; i < entry_count; ++i) {
        state->entries[i] = entries[i];
    }
    state->message = message;

    if (demo->prompt_phase == DEMO_PROMPT_WAITING || demo->prompt_phase == DEMO_PROMPT_SENT) {
        (void)snprintf(prompt_id, 32, "demo-%u", (unsigned)demo->prompt_serial);
        state->prompt_active = true;
        state->prompt_id = prompt_id;
        state->prompt_tool = prompt->tool;
        state->prompt_hint = prompt->hint;
        state->prompt_hint_truncated = false;
    }
}

static void demoTick(esp_gsp_handle_t ui, void *ctx)
{
    (void)ui;
    struct demo_state *demo = ctx;
    app_buddy_state_t state;
    char message[160];
    const char *entry_ptrs[APP_BUDDY_ENTRY_ROWS] = {0};
    char prompt_id[32];
    char decided_entry[64];

    build_demo_state(demo, &state, message, sizeof(message), entry_ptrs, prompt_id, decided_entry);
    app_buddy_apply(demo->controller, &state);

    app_buddy_action_t action;
    if (app_buddy_take_action(demo->controller, &action)) {
        if (demo->prompt_phase == DEMO_PROMPT_WAITING) {
            demo->prompt_phase = DEMO_PROMPT_SENT;
            demo->clear_prompt_tick = demo->connected_ticks + DEMO_PROMPT_CLEAR_TICKS;
            demo->last_allow = action.decision == APP_BUDDY_DECISION_ALLOW_ONCE;
            demo->last_decided_prompt = demo->active_prompt_index % DEMO_PROMPT_COUNT;
            demo->have_decision = true;
            if (demo->last_allow) {
                demo->allow_count++;
            } else {
                demo->deny_count++;
            }
            fprintf(stderr, "buddy_host: prompt %s -> %s\n", action.prompt_id,
                    demo->last_allow ? "allow_once" : "deny");
        } else {
            fprintf(stderr, "buddy_host: discarded stale action for %s\n", action.prompt_id);
        }
    }

    ++demo->ticks;
    advance_link(demo);
}

static void apply_demo_stage(struct demo_state *demo)
{
    const char *stage = getenv("BUDDY_DEMO_STAGE");
    if (!stage || !stage[0] || strcmp(stage, "dashboard") == 0) {
        enter_connected(demo, true);
        return;
    }
    if (strcmp(stage, "prompt") == 0) {
        enter_connected(demo, true);
        demo->connected_ticks = DEMO_PROMPT_FIRST_TICKS;
        demo->prompt_phase = DEMO_PROMPT_WAITING;
        demo->active_prompt_index = 0U;
        return;
    }
    if (strcmp(stage, "prompt_long") == 0) {
        enter_connected(demo, true);
        demo->connected_ticks = DEMO_PROMPT_FIRST_TICKS;
        demo->prompt_phase = DEMO_PROMPT_WAITING;
        demo->active_prompt_index = 2U;
        return;
    }
    if (strcmp(stage, "stale_prompt") == 0) {
        enter_connected(demo, true);
        demo->connected_ticks = DEMO_PROMPT_FIRST_TICKS;
        demo->prompt_phase = DEMO_PROMPT_WAITING;
        demo->active_prompt_index = 0U;
        demo->force_stale = true;
        return;
    }
    if (strcmp(stage, "context_over") == 0) {
        enter_connected(demo, true);
        demo->force_context_over = true;
        return;
    }
    if (strcmp(stage, "battery_low") == 0) {
        enter_connected(demo, true);
        demo->battery_percent = 12U;
        demo->battery_charging = false;
        return;
    }
    if (strcmp(stage, "battery_charging") == 0) {
        enter_connected(demo, true);
        demo->battery_percent = 76U;
        demo->battery_charging = true;
        return;
    }
    if (strcmp(stage, "battery_invalid") == 0) {
        enter_connected(demo, true);
        demo->battery_valid = false;
        return;
    }
    if (strcmp(stage, "asleep") == 0) {
        enter_connected(demo, true);
        demo->start_asleep = true;
        return;
    }
    if (strcmp(stage, "settings") == 0) {
        enter_connected(demo, true);
        demo->suppress_prompts = true;
        return;
    }
    if (strcmp(stage, "waiting") == 0) {
        demo->link = DEMO_LINK_ADVERTISING;
        demo->link_ticks = 0;
        demo->connected_ticks = 0;
        demo->has_state = false;
        return;
    }
    if (strcmp(stage, "pairing") == 0) {
        demo->link = DEMO_LINK_PAIRING;
        demo->link_ticks = 0;
        demo->has_state = false;
        demo->passkey = next_passkey(0U);
        return;
    }
    fprintf(stderr, "buddy_host: unknown BUDDY_DEMO_STAGE='%s', using dashboard\n", stage);
    enter_connected(demo, true);
}

esp_gsp_err_t gsp_bridge_app_init(esp_gsp_handle_t ui)
{
    memset(&s_demo, 0, sizeof(s_demo));
    s_demo.ui = ui;
    s_demo.battery_valid = true;
    s_demo.battery_percent = 82U;
    s_demo.battery_charging = false;
    esp_gsp_err_t err = app_buddy_create(ui, &s_demo.controller);
    if (err != ESP_GSP_OK) {
        return err;
    }
    app_buddy_set_settings_listener(s_demo.controller, &s_host_settings_listener);
    apply_demo_stage(&s_demo);
    if (s_demo.start_asleep) {
        app_buddy_set_screen_asleep(s_demo.controller, true);
    }
    demoTick(ui, &s_demo);
    s_demo.timer = esp_gsp_timer_create(ui, DEMO_TICK_MS, demoTick, &s_demo);
    if (!s_demo.timer) {
        (void)app_buddy_destroy(&s_demo.controller);
        return ESP_GSP_ERR_NO_MEM;
    }
    return ESP_GSP_OK;
}

void gsp_bridge_app_deinit(esp_gsp_handle_t ui)
{
    (void)ui;
    if (s_demo.timer) {
        const esp_gsp_err_t timer_err = esp_gsp_timer_delete(s_demo.ui, s_demo.timer);
        if (timer_err != ESP_GSP_OK) {
            fprintf(stderr, "buddy_host: timer cleanup failed (%d)\n", (int)timer_err);
        }
        s_demo.timer = NULL;
    }
    fprintf(stderr,
            "buddy_host: ticks=%u allowed=%u denied=%u reconnects=%u\n",
            (unsigned)s_demo.ticks, (unsigned)s_demo.allow_count,
            (unsigned)s_demo.deny_count, (unsigned)s_demo.reconnects);
    const esp_gsp_err_t err = app_buddy_destroy(&s_demo.controller);
    if (err != ESP_GSP_OK) {
        fprintf(stderr, "buddy_host: controller cleanup failed (%d)\n", (int)err);
    }
}
