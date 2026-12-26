# app_buddy

Portable ESP Buddy GSP scene and controller. It contains no ESP-IDF/BLE/NVS
code, so the exact same controller and generated scene run on ESP-Mosaico and
in the Host simulator.

## Responsibility

- Owns the 480x480 GSP scene (`ui/main.json`) and its generated setters/events.
- Translates an `app_buddy_state_t` snapshot into the large-type three-page
  UI (状态 / 用量 / 连接), plus full-screen pairing, waiting, approval and
  result layers, at most 10 times per second.
- Drives a PageFlow: footer arrow callbacks and horizontal swipes select
  status/usage/connection; arrows are disabled at the first/last page.
- Tracks local prompt state: a prompt is shown once, a tap produces one action,
  the prompt is hidden while the Host catches up, and a 1.5 s confirmation is
  shown before returning to the dashboard.
- Never talks to BLE, the Buddy protocol, NVS, or the clock directly. Platform
  adapters (`app_buddy_ble` on device, `host/platform_pc.c` on PC) supply state
  and consume at most one pending action.

Public API: [`include/app_buddy.h`](include/app_buddy.h). The only dependency is
`esp-gsp`; `host/` is excluded from the ESP32 component build.

## Lifecycle and threading

```c
esp_gsp_err_t app_buddy_create(esp_gsp_handle_t ui, app_buddy_handle_t *out);
app_buddy_apply(handle, &state);              /* call serially on the GSP loop */
if (app_buddy_take_action(handle, &action)) { /* send action.prompt_id */ }
app_buddy_reopen_prompt(handle, prompt_id);   /* adapter could not enqueue reply */
app_buddy_destroy(&handle);                    /* after GSP dispatch is quiesced */
```

- `app_buddy_create` allocates one controller and registers a GSP event
  callback for the two approval buttons and the two page arrows. `ui` must
  outlive the controller. The page selection is read back with
  `esp_gsp_page_flow_get_page()` so swipe changes update the pager.
- Call `app_buddy_apply` from the GSP timer/callback context (the platform
  adapters use a 100 ms GSP timer). All setters enrich GSP state and are
  coalesced: unchanged text is not re-sent. Do not call it from another task.
- `app_buddy_take_action` returns true once per accepted tap. `prompt_id` is the
  id that was visible when the tap happened (a tap-time snapshot), borrowed
  until the next accepted action or `app_buddy_destroy`. Pending actions are
  discarded if that prompt is cleared, replaced, goes stale or the link drops.
- `app_buddy_reopen_prompt(handle, prompt_id)` re-arms the matching prompt after
  the adapter reports an enqueue failure or core action error; it returns true
  only when an actively resolved prompt with that exact id was reopened. The
  next apply shows it again.
- `app_buddy_destroy` clears the event callback before freeing. There is no
  background task or timer owned by this component.
- Passing `NULL` to `app_buddy_apply` is equivalent to an unavailable-link
  snapshot. It is not an error path.

## Snapshot rules

`app_buddy_state_t` strings are borrowed and must remain valid for the call.
The compact display fields use the limits below; longer inputs are truncated at
a UTF-8 boundary before caching.

| Field | Unit / range | Display rule |
|---|---|---|
| `link` | enum | Selects the waiting layer copy, pairing layer, or main three-page UI. |
| `simulated` | bool | Shows the small amber `SIM` badge in the main header. Host adapter sets true; device sets false. |
| `bonded` | bool | `已绑定` / `未绑定` on the connection page (from transport state). |
| `has_passkey`, `passkey` | 0..999999 | `PAIRING` is shown only with a valid six-digit passkey; formatted `NNN NNN`. |
| `has_state`, `live` | bool | No state → waiting layer. Stale state → `已离线` (STANDBY); approval overlay hidden and non-interactive. |
| `total`, `running`, `waiting` | uint32 counts | Status page: 会话 / 运行中 / 待审批 numbers + labels; usage page: one summary line. |
| `tokens` | uint64 tokens | Usage page big number plus footer peek; compact `K`/`M`/`B` (`1.28M`). |
| `has_context`, `context_value`, `context_window` | tokens | Usage page percentage (may exceed 100) + 10px bar (bar clamped 0..100) + raw used/window. Empty → `--`. |
| `has_time`, `local_epoch` | local Unix seconds | `HH:MM` local wall clock; `--:--` until a time sync event arrives. |
| `message` | UTF-8, NULL allowed, ≤256 bytes | Up to two wrapped lines with ellipsis. Empty → state-specific Chinese fallback. |
| `entry_count`, `entries[4]` | UTF-8 strings, ≤256 bytes each | Only `entries[0]` is shown as the 最近 row; no entry → `暂无会话动态`. The adapter still clamps core entries to four. |
| `prompt_active`, `prompt_id` | UTF-8, ≤128 bytes id | Only shown while `live`; a new non-empty id opens the approval overlay. The id is the deduplication key until the Host clears or replaces the prompt. |
| `prompt_tool` | UTF-8, ≤64 bytes (cache 96) | Tool heading; fallback `tool`. |
| `prompt_hint` | UTF-8, ≤1024 bytes | Prompt body, wrapped and ellipsized. |
| `prompt_hint_truncated` | bool | Stored for adapters for future hints; the UI always ellipsizes to the box and does not claim completeness. |

Status word precedence while connected: `已离线` when not live, `等待审批` when
a prompt is active or `waiting > 0`, `工作中` when `running > 0`, otherwise
`空闲`. When disconnected the main layer is hidden behind the full-screen
waiting/pairing layer:

| link / state | Layer | Title/copy |
|---|---|---|
| `PAIRING` + valid passkey | pairing | large `NNN NNN` code, 确认配对码 |
| `ADVERTISING` | waiting | 等待连接 / 打开 DSH 的 ESP Buddy 插件，选择 DeepSeek-Mosaico / 正在广播 |
| `CONNECTING` | waiting | 正在连接 / 正在完成蓝牙安全连接 / 正在连接 |
| `CONNECTED`, no state yet | waiting | 已连接 / 正在等待电脑发送状态数据 / 已连接 |
| `PAIRING`, no valid passkey | waiting | 准备配对 / 正在准备蓝牙配对码 / 正在准备配对 |
| `UNAVAILABLE` | waiting | 蓝牙不可用 / 蓝牙启动失败，请重启设备后重试 / 蓝牙不可用 |

The three pages share a fixed header (brand, SIM on Host, clock) and footer
(`用量 · 上下文` + page arrows `‹ 1 / 3 ›`). Tapping the active arrow calls
`esp_gsp_page_flow_set_page(..., animated=false)`; swipes are handled by the
PageFlow itself.

### Approval handling

1. A new prompt id sets the overlay, tool and body. The buttons are live only
   while this overlay is visible and the snapshot is live.
2. A tap records `ALLOW_ONCE` or `DENY` together with a **copy of that prompt
   id**, marks that id resolved locally, hides the prompt immediately, stores
   one pending action, and shows the full-screen result layer (`已允许一次` /
   `已拒绝`, green ✓ or red ✕ ring, `选择已发送到电脑`) for `RESULT_TICKS = 15`
   apply ticks (1.5 s at 10 Hz). Repeated taps are ignored and the main layer
   stays hidden while a prompt or result is on screen.
3. The Host adapter calls `app_buddy_take_action` and sends the reply through
   the Buddy core. The Host usually clears or replaces the prompt soon after;
   until then the old id stays hidden.
4. A different prompt id replaces the old one and cancels any confirmation.
   Losing the link, clearing/replacing the prompt, or `live=false` discards an
   unconsumed pending action; a reply is never posted for another prompt.
5. If the adapter cannot enqueue the reply or the core emits `ERROR_ACTION`
   (stale/missing prompt, full queue), it calls `app_buddy_reopen_prompt` for
   the same id; the next apply shows that prompt again for a retry.

The 1.5 s confirmation is UI-local, not protocol state or delivery proof. The
device adapter logs the enqueue result and handles core `ERROR_ACTION`; the
Buddy protocol has no application-level delivery ACK.

## Scene and assets

`ui/main.json` is generated by [`tools/buddy_ui_generate.py`](../../tools/buddy_ui_generate.py).
Object names and binds are the contract used by `app_buddy.c`; edit the
generator, rerun it, then rebuild. The GSPC-generated API header (`bundle_gsp.h`)
lives in the build directory.

- 480x480 RGB565, flat solid `#0B0F17` background (no gradient, images or
  decorative orbs); fixed header + 346px PageFlow
  (`page_status` / `page_usage` / `page_connection`) +
  fixed footer; full-screen waiting, pairing, approval and result layers.
  Main content respects the physical 60px rounded corners.
- Three-page layout is generated from `tools/buddy_ui_generate.py`; the
  approval prompt body is 24px wrap/ellipsis up to five lines, the tool name
  is 40px, and approval buttons are 210×76px. Status words are 67px Bold;
  page titles 31px Bold; connection state 57px Bold; waiting/result titles
  45px Bold; waiting pair hints 24px Regular.
- Fonts: DejaVu Sans for numerals/Latin; Source Han Sans SC 24px Regular for
  all dynamic Chinese and state copy; Source Han Sans SC Bold for large static
  headings/buttons (67/57/45/31/26px). The full dynamic charset is still
  `charset_buddy.txt`: 1,938 characters, 1,803 Han (top-1800 frequency + all
  Host demo / UI strings). Regenerate the regular subset with
  `tools/build_font_charset.py`; the bold subset with
  `tools/build_bold_font.py` (OFL Source Han Sans SC Bold, commits only the
  subset). Both are build-time inputs; GSPC bakes only referenced glyphs.
- The firmware bundle is compiled with **`FONT_CODEC a8_rle`** through the
  project-local [`cmake/buddy_ui_bundle.cmake`](../../cmake/buddy_ui_bundle.cmake)
  adapter (Mosaico's wrapper does not forward `FONT_CODEC`). With RLE the new
  `bundle.gspb` is **884,048 bytes**, `ui_apps.bin` 884,112 bytes, leaving
  **164,464 bytes (15.7%)** of the 1 MiB `ui_apps` partition. With plain A8
  the same scene is ~1.5 MiB and would not fit. The layout still fits with
  default `a8` only if the 24px CJK charset is drastically reduced.
- Characters outside the 24px charset will not render from dynamic state.
  Current coverage is the same 1,938-character corpus as the first UI; the
  activity list was shortened to the latest entry, not the font coverage.
- **Top-bar battery (v1.2.0)**: `battery_value` (normal `82%` / invalid `--`),
  `battery_charging` (green `充电 76%`) and `battery_low` (red `低电 12%`) are
  mutually exclusive labels between the brand and clock. `app_buddy.c` owns
  the ≤20 % low threshold; values come from `app_buddy_state_t.battery_*`.
  SIM preview moves its badge to x=208 to make room.
- **Sleep layer (v1.3.0)**: topmost pure-black `sleep_layer` + dim `按 AI 键点亮`
  hint. `app_buddy_set_screen_asleep(handle, bool)` hides every interactive layer
  and sets `main_visible`/`prompt_interactive=false`; `app_buddy_screen_asleep()`
  reads the state. Logical layer wants are cached so wake restores the latest
  main/prompt/waiting/pairing/result layer; `apply()` keeps updating state while
  asleep. It was 118 objects before the settings drawer. No touch-wake,
  auto-timeout or MCU deep sleep.
- **Settings drawer (v1.4.0)**: GSP native top-edge `settings_drawer` (full-screen)
  with `brightness_slider` (20..100, SCREEN `brightness_value`), `haptic_switch`
  (arrival vibration), `sound_switch` (arrival chime), labels/cards and an
  `上滑收起` hint. Pull down from the top edge of the three pages to open; drag
  up to close. `app_buddy_set_settings()` initializes the controls;
  `app_buddy_set_settings_listener()` receives `brightness_preview/commit`,
  `haptics_changed`, `sound_changed` on the render task. `on_component_event()`
  tracks Drawer motion: PageFlow is disabled while the sheet moves/is open and
  Drawer edge pull is enabled only when the main pages are awake & active.
  Leaving the main page (prompt/waiting/pairing/result) closes the drawer.
  Total objects 140. Brightness slider events carry the authored 20..100 arg;
  toggle callbacks read the updated GSP getter.
- `ui/images/plugin-icon.svg` is the ESP Buddy plugin artwork (MIT); it is
  rasterized by GSPC at four displayed sizes. `ui/images/LICENSE.dsh-esp-buddy.txt`
  and the font licenses are kept beside the assets.

## Host adapter (`host/platform_pc.c`)

`gsp_add_backend` builds the shared controller plus a deterministic demo Host.
No BLE, DSH data, or device state is used. The dashboard shows `SIM`.

- Timeline: connected status page → first prompt after 2.5 s → after a decision
  a short Host settle (1.2 s) → next prompt 3 s later, cycling four sample prompts
  (Chinese and English, including a long wrapped/ellipsized one). At 42 s the
  simulated Host drops the link: 2 s advertising → 3 s pairing with passkey →
  0.8 s connecting → connected dashboard again.
- `BUDDY_DEMO_STAGE` selects an initial state for screenshots or manual review:
  `dashboard` (default), `prompt`, `prompt_long`, `stale_prompt`, `context_over`,
  `battery_low`, `battery_charging`, `battery_invalid`, `asleep`, `pairing`, `waiting`.
  The default battery is 82 % normal; the three battery stages use 12 %, 76 %
  charging and invalid respectively; `asleep` calls `app_buddy_set_screen_asleep`
  after create. `stale_prompt` sets `live=false` while a prompt exists
  (to verify the UI hides it); `context_over` shows 250K used in a 200K window
  (to verify raw used text and the clamped bar). Use the footer arrows (or a
  horizontal drag) to reach usage/connection; `SIM` stays visible in the Host
  header only.
- The Host contract is `gsp_bridge_app_init(ui)` / `gsp_bridge_app_deinit(ui)`
  in `host/`; it uses a 100 ms GSP timer and prints action/cleanup summaries on
  stderr. The ten simulator scenarios in `../../tests/sim/` cover dashboard,
  page arrows/swipe, allow, deny, long prompt, stale prompt, context overage,
  pairing, waiting and the automatic repeated-prompt cycle.
