# ESP Buddy (ESP-Mosaico) development

Read the owning component README before editing. Keep the dependency graph
acyclic: `main -> app_buddy_ble -> app_buddy/esp-gsp`, `main -> app_display ->
BSP/ESP-GSP`, `main -> Iris/Recovery`. Public headers live in `include/`; private
state stays in implementation files. No application component includes `main`.

## Scope and safety

- This port is being brought up simulator-first. Do not flash/install/reboot the
  board, call Iris RPC, take device screenshots, erase NVS, or change the DSH
  profile/plugins unless the user explicitly approves hardware/host changes.
  Firmware compile and Host simulator runs are allowed. First user-approved
  real-device validation was completed on 2026-12-24
  (`docs/real-device-test.md`); later device/DSH-profile changes still need
  explicit approval.
- Never present Host demo data as live DeepSeek Harness data. The Host backend
  sets `simulated = true` and the dashboard shows `SIM`; real data only comes
  from the BLE adapter. Keep the badge visible on dashboard states and keep docs
  clear about the difference.
- Preserve Vibe Mode NVS and shared configuration. Do not initialize/format
  NAND or automatically erase NVS on errors; log the failure, keep the UI and
  Recovery available, and let the user act. Keep credentials out of source,
  sdkconfig defaults, logs and diagnostics.
- If NAND is ever added, use the BSP `mosaico_nand_storage` component and follow
  Vibe Mode's shared-volume rules from the workspace template; never mount
  `spi_nand_flash`/LittleFS directly or format automatically.

## Architecture rules

- `components/app_buddy` is portable GSP-only UI/controller code: no ESP-IDF,
  BLE, NVS or clock calls. Platform adapters supply `app_buddy_state_t` and
  consume `app_buddy_action_t`. Call `app_buddy_apply` only from GSP
  callbacks/timers (single serial UI context), respect borrowed-string lifetimes,
  and consume each action once (`app_buddy_take_action`).
- `components/app_buddy_ble` is the only owner of Buddy core + NimBLE. It
  initializes its resources after NVS is ready, maps transport/core snapshots to
  the shared state, and sends approvals via core APIs. `main` owns NVS init and
  the opaque handles; keep the composition root free of UI/protocol logic.
- `third_party/` copies are unmodified upstream MIT components. Do not patch
  them in place; re-vendor a reviewed revision or put behavior in application
  components. Never edit `managed_components/`. Update `third_party/README.md`
  and `ATTRIBUTION.md` when assets or vendored code change.
- Keep the real BLE name `DeepSeek-Mosaico` unless compatibility is deliberately
  rechecked; the host plugins use the NUS service UUID and Buddy protocol v2.

## UI, fonts and bundle budget

- **Do not hand-edit `components/app_buddy/ui/main.json`.** Edit
  `tools/buddy_ui_generate.py`, regenerate, then rebuild. Object names/binds and
  generated setters are the controller contract.
- The Mosaico `ui_apps` partition is exactly 1 MiB (`0x100000`). The current
  large-type three-page UI (solid `#0B0F17` background, no orbs) produces an
  884,048-byte GSPB and an 884,112-byte `ui_apps.bin` (164,464 bytes / 15.7%
  headroom), using `FONT_CODEC a8_rle`
  through the project-local `cmake/buddy_ui_bundle.cmake` adapter. The Mosaico
  wrapper does not forward `FONT_CODEC`; if you replace that adapter, keep RLE
  or shrink the 24 px CJK charset drastically. Re-check the build's
  `Resource usage estimate` after changing glyphs, sizes, images or text.
  Do not change the partition layout or Vibe Mode partitions to make room.
- Dynamic Chinese text is a 24 px Source Han Sans SC Regular subset using
  `ui/fonts/charset_buddy.txt` (1,938 chars / 1,803 Han: ASCII, curated
  punctuation, top-1,800 frequency Hanzi, Host-demo/UI/controller strings).
  Large headings/buttons use the Bold subset at 67/57/45/31/26 px (scripts:
  `tools/build_font_charset.py`, `tools/build_bold_font.py`); small UI labels
  use the 16 px regular subset. Latin-only dynamic labels declare narrow
  charsets. Do not reintroduce a full GB2312 subset at multiple sizes.
- Dynamic labels need `font_charset`/`font_charset_file`; every new dynamic
  string must stay within the baked set or show a missing glyph. Note this in
  README/tests when changing sample prompts.
- Keep fonts/licenses beside their assets. Plugin icon is MIT from dsh-esp-buddy;
  DejaVu and Source Han Sans have their own license files.

## Verification

- Host: `python tests/run_sim_scenarios.py` (all sixteen scenarios must pass) and
  `python mosaico.py project sim --project projects/buddy --headless --duration 1`.
  Use `BUDDY_DEMO_STAGE=dashboard|prompt|prompt_long|stale_prompt|context_over|battery_low|battery_charging|battery_invalid|asleep|pairing|waiting` for state
  screenshots. Inspect PNGs for clipping/overlap; scenario assertions do not
  judge visual quality or glyph coverage.
- Host sources should compile cleanly under `-Wall -Wextra -Werror` (see the
  manual `gcc -fsyntax-only` check in commit notes); the CMake backend itself
  uses `-O3` without warnings-as-errors.
- Firmware: activate the pinned ESP-IDF from the workspace, run
  `idf.py -D IDF_TARGET=esp32s31 build` in this directory, and report the real
  exit code and artifact/warning status. A build proves compilation only, not
  BLE pairing, touch input, panel alignment or actual DSH integration.
- IMU auto-rotate (v1.1.1+): `components/app_orientation` owns the BMI270 task
  and pure logic; `tests/run_orientation_logic.py` must pass. Follow the
  official Vibe Mode rule: raw BMI270 axes, `|z|<0.80`, 1.7x dominant axis,
  300 ms dwell, flat holds; mapping `y>0→0`, `x>0→90`, `y<0→180`, `x<0→270`.
  Rotate inside the borrowed `esp_display_presenter`
  (`esp_display_presenter_set_rotation`) — never BSP
  `bsp_display_set_rotation()`/CO5300 MADCTL. The main task is
  the *only* display lifecycle task: it takes targets from
  `app_orientation_take_rotation()` and calls `app_display_rotate()`, which
  pauses GSP, quiesces/sets presenter rotation, then resumes/flushes.
  Do not touch display lifecycle from the IMU task or a GSP callback. Iris
  screenshots capture the pre-panel buffer and cannot prove
  physical rotation direction; verify on the panel. Version lives in both
  `CMakeLists.txt` (`project(... VERSION)`) and `sdkconfig.defaults`
  (`CONFIG_APP_PROJECT_VER`); update both and the connection-page label.
- Update tests/README and docs when behavior, demo stages, bundle numbers or
  hardware prerequisites change. Do not claim physical validation without it.
- Battery/approval feedback (v1.2.0+): `components/app_feedback` owns BQ27220
  polling, the motor/ES8311 cue task, and `app_feedback_*` APIs. Only a new
  live prompt id may trigger a cue (two 90 ms pulses + 440 ms chime); do not
  add page-turn haptics or allow/deny sounds (user explicitly declined them).
  Battery shows normal percent, green `充电 NN%` (`current_ma > 0`), red
  `低电 NN%` at ≤20 % on battery, `--` invalid. UI label threshold is in
  `app_buddy.c`; tasks are optional and failures must never block BLE/UI.
- AI-key sleep (v1.3.0+): `components/app_controls` polls GPIO7 in a 20 ms GSP
  timer (40 ms debounce, press edge) and toggles `app_buddy_set_screen_asleep`.
  Sleep is a topmost pure-black `sleep_layer`; all interactive layers are
  hidden and controller input guards are false. It is display sleep, not MCU
  deep sleep: BLE/IMU/battery/approval cue keep running. New live prompt ids
  auto-wake the screen before the cue. Do not add touch-wake or keep prompt
  interactive while asleep. Object count was 118 before the settings drawer.
- Settings drawer (v1.4.0+): GSP native `drawer` (top edge, full 480 px sheet)
  with brightness slider (20..100), arrival-haptics and arrival-sound toggles.
  `app_buddy` owns the UI events; `app_buddy_set_settings_listener` forwards to
  `main`, which persists via `components/app_settings` NVS `buddy_settings` and
  queues brightness to `app_display_request_brightness` for the display
  lifecycle task (pause → `bsp_display_brightness_set` → resume/flush). Keep
  Drawer/PageFlow enabled-gating via `on_component_event`; do not allow edge
  pull on prompt/waiting/pairing or asleep. New prompts close an open drawer.
  Never add page-turn/allow-deny sounds or haptics; switches only gate the
  approval-arrival cue. Object count is now 140.
