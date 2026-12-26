# app_buddy_ble

Device-only link adapter between the vendored Buddy core/BLE transport and the
portable `app_buddy` UI controller. It is the only code in this project that
creates real Bluetooth LE resources.

## Responsibility

- Owns one Buddy core instance (`third_party/esp_desktop_buddy`) and one NimBLE
  transport instance (`third_party/esp_desktop_buddy_transport_ble`).
- Advertises as `DeepSeek-Mosaico` through the Nordic UART Service used by the
  Buddy host plugins.
- Requires MITM bonding with display-only IO and enables LE Secure Connections
  (not SC-only in Kconfig): the six-digit passkey is exposed to the UI and
  confirmed on the computer.
- Polls the core and transport every 100 ms (GSP timer), converts the snapshot
  to `app_buddy_state_t`, and calls `app_buddy_apply` on the GSP serial context
  (three-page UI, pager and approval overlays share the same timer).
- Drains `app_buddy_take_action` and sends `allow_once`/`deny` through the core
  (`esp_desktop_buddy_prompt_approve_once` / `..._deny`).
- Captures `ESP_DESKTOP_BUDDY_EVENT_TIME_SYNC` in the core event sink and
  converts it to a moving local clock. The Buddy snapshot does not carry time.
- Captures core `ERROR_ACTION` events; if a queued reply is rejected, the
  matching prompt is reopened for retry through `app_buddy_reopen_prompt`.
- Copies the device-local battery snapshot (`app_feedback_power_get`) into
  `app_buddy_state_t` for the top-bar gauge; this is not part of the Buddy
  protocol.
- Tracks the visible prompt id and calls `app_feedback_approval_arrived()` once
  for a new live prompt (two haptic pulses + chime). Reopening the same id or a
  stale prompt does not repeat; clearing/disconnecting resets tracking. Page
  turns and allow/deny never trigger feedback. If the AI-key sleep layer is
  active when a new live prompt arrives, it first wakes the screen so the
  prompt is visible, then queues the cue.

Public API: [`include/app_buddy_ble.h`](include/app_buddy_ble.h). No UI code is
duplicated here.

## Creation contract

```c
nvs_flash_init();                                  /* main owns NVS init */
app_buddy_create(ui, &controller);
app_buddy_ble_create(ui, controller, &link);       /* on ESP_OK link lives until reboot */
```

- Call after `esp_gsp_esp_lcd_start` and `app_buddy_create`. `ui` and the
  controller must outlive the link.
- NVS must be initialized by the caller. `esp_buddy_ble` never initializes,
  formats, or erases NVS: the partition is shared with Vibe Mode and Wi-Fi
  configuration. A failed NVS init is handled by `main`, which skips the link
  and shows the offline overlay while Recovery remains reachable.
- At most one BLE transport can exist. Resources live until reboot; there is no
  stop/delete API because nothing tears down the UI or BLE host stack. If create
  fails, `*out_handle` is NULL and partially created objects are released when
  their delete calls succeed. If transport/core teardown itself fails, the link
  context (and its callback/mutex storage) is intentionally retained and the
  error is logged, so a later core event cannot call into freed memory.
- Failure returns an ESP-IDF error (`ESP_ERR_INVALID_ARG`, `ESP_ERR_NO_MEM`, or
  a NimBLE/core error). `main` logs it and applies an `UNAVAILABLE` snapshot so
  the screen explains the problem; `iris_ota_support` still runs.

## Link and data mapping

Transport state comes from `esp_desktop_buddy_transport_ble_get_state`:

| Transport condition | `link` |
|---|---|
| connected + encrypted + subscribed + tx_ready | `CONNECTED` |
| has_passkey | `PAIRING` (controller formats `NNN NNN`) |
| connected, but security/subscription not ready | `CONNECTING` |
| otherwise | `ADVERTISING` |

`UNAVAILABLE` is applied only by `main` when this component could not start.

- `has_state`, `live`, `total`, `running`, `waiting`, `tokens` and context
  validity/value/window come from `esp_desktop_buddy_get_snapshot_info`.
- `bonded` comes from the transport state and drives the 已绑定/未绑定 value on
  the connection page; `has_passkey`/`passkey` drive the pairing layer.
- Message and up to four entry strings are copied into adapter-owned buffers
  and borrowed by the snapshot for the apply call. Buddy core can keep more
  entries; the UI shows at most `APP_BUDDY_ENTRY_ROWS` (4).
- A prompt is marked active only when `info.prompt_present` and a non-empty
  prompt id was read. Tool/hint getters fill the prompt body; read failures
  leave safe empty values and the controller substitutes fallbacks. Because
  each getter locks separately, the id is read again after tool/hint; a changed
  id drops the torn prompt and the next tick retries.
- Prompt display is additionally gated on `info.live` by the controller: a
  stale (30 s without updates) prompt is hidden instead of accepting replies
  the core would reject.
- `simulated` is always false.

### Time sync

`esp_desktop_buddy_time_sync_t.epoch` is a UTC Unix timestamp and `tz_offset`
is the east-positive UTC offset in seconds, validated by
`esp_desktop_buddy_time_sync_valid`. The event sink runs in the core's context;
it stores epoch, offset, and `esp_timer_get_time()` under a FreeRTOS mutex. The
GSP timer copies them and computes `local_epoch = epoch + tz_offset + elapsed`.
Until the first valid event the clock shows `--:--`. The Host plugin resends
time periodically, so a later event simply replaces the stored base.

### Approval replies

A tap marks the prompt resolved in the controller immediately and stores a
pending action with the **prompt id visible at tap time**. On the next tick the
adapter calls the core approve or deny function with that id; the core validates
it against the live pending prompt and queues the reply over NUS. The answer is
never queued twice: `app_buddy_take_action` consumes it once.

Failure handling:

- The core reply function is non-blocking and only confirms inbox enqueue. An
  immediate error is logged and `app_buddy_reopen_prompt` re-shows the prompt.
- If the core later rejects the action (`ERROR_ACTION`: stale/missing prompt or
  full queue), the event sink records the failure; the next tick reopens the
  matching prompt if it is still active. A stale prompt is hidden by the
  controller, so this does not make a dead prompt interactive.
- There is **no application-level delivery ACK** from the Host. The 1.5 s local
  confirmation is not delivery proof; Host state (cleared/replaced prompt) and
  its timeout remain authoritative. A reply accepted by the core but lost in
  transit is not retried automatically.

## Threading notes

The GSP timer and event callbacks run on the GSP render task and are serialized;
`link_tick` performs core polling and state application there. Core getters use
the core's state mutex; the event sink runs on the core task and only shares the
small time/event-failure mutex with the render task. No lock-order inversion was
found in review. Core polling in the render callback is still a long-term
architecture risk (see `docs/code-review-2026-12-24.md`); move polling to an
application task if callbacks later need to grow or block.

## Configuration

Required Kconfig defaults are in the project's `sdkconfig.application.defaults`:

- `CONFIG_BT_ENABLED=y`, `CONFIG_BT_NIMBLE_ENABLED=y`, peripheral + broadcaster
  roles with central/observer disabled, one connection.
- NimBLE external allocation and warning log level.
- Bonding requires a usable NVS partition; the project does not erase it on
  errors.

BLE advertising name is `DeepSeek-Mosaico` (`BUDDY_ADVERTISING_NAME`). Keep it
under the 29-byte legacy advertising limit if you change it. The host plugins
discover the device by the NUS service UUID; the visible name is for the user.

Dependencies: `app_buddy`, `esp_desktop_buddy`, `esp_desktop_buddy_transport_ble`,
`esp_timer`; private: `app_feedback`, FreeRTOS, logging. Third-party component revisions and
licenses are documented in [`third_party/README.md`](../../third_party/README.md).
Only the two upstream Buddy components are reused; no BLE stack or protocol code
is copied into this component.

## Not in scope

Buddy command handlers (name/owner/unpair/status) are registered as empty;
the current host plugins do not require them for live state and approvals and
would receive the core's unsupported acknowledgement. Role packs/Folder Push,
animated emotions, settings persistence, and multi-app navigation are also not
ported. Those capabilities do not affect Buddy protocol v2 state or permission
replies.
