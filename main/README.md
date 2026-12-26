# main: device composition root

Initializes platform services and composes the Buddy UI, the real BLE link, and
Recovery in a fixed order. It contains no input handling, drawing rules, protocol
state, or exported headers.

Startup:

1. `esp_iris_boot_probe()` (non-fatal), `nvs_flash_init()` (no erase on failure),
   `app_settings_start()` (load saved brightness/haptics/sound; defaults on
   failure), and `iris_ota_support_start()` so Recovery stays reachable.
2. Load the deployable GSP bundle with `ui_bundle_open()`, initialize the
   CO5300 panel/touch policy with `app_display_init()`, start GSP, attach Iris
   screen mirroring.
3. `app_buddy_create()` registers the shared UI controller, action callbacks and
   Drawer component events. `main` registers the settings listener, restores
   `app_buddy_set_settings()` from `app_settings`, and queues the saved initial
   brightness via `app_display_request_brightness()`.
4. `app_feedback_start()` starts the optional battery task and the motor/ES8311
   approval-cue task (v1.2.0). Failure only logs; BLE/UI continue.
5. `app_controls_start(ui, controller)` (v1.3.0) polls the AI key from a 20 ms
   GSP timer to toggle the black sleep layer. Failure only logs.
6. `app_buddy_ble_create()` starts the Buddy core + NimBLE NUS transport and a
   100 ms GSP polling timer.
7. `app_orientation_start()` probes/starts the BMI270 and a 50 Hz task. After
   BLE setup, `app_main` stays alive as the display lifecycle task: it takes
   the orientation target from `app_orientation_take_rotation()` and calls
   `app_display_rotate()` (GSP pause → presenter quiesce/set_rotation →
   resume/flush; no BSP MADCTL rotation). The same loop takes queued brightness
   values and calls `app_display_set_brightness()` (pause → CO5300 0x51 via BSP
   → resume/flush). Slider previews coalesce; release persists via
   `app_settings_set_brightness()`.
   This is the only task allowed to serialize display lifecycle changes.
8. If NVS or BLE startup fails, main logs the ESP-IDF error and applies an
   `APP_BUDDY_LINK_UNAVAILABLE` snapshot so the panel explains the fault; GSP
   and Recovery keep running. Other startup failures keep the template policy:
   Recovery remains available when the UI bundle or display cannot start.

The Wi-Fi configuration example from the template was removed; this app does not
connect to Wi-Fi. Shared NVS content (including Vibe Mode settings and BLE
bonding keys) is never erased or rewritten here. A successful BLE link stays
alive until reboot; main owns the opaque UI/controller/link handles and never
reaches into their internals.

Private dependencies: `app_buddy`, `app_buddy_ble`, `app_controls`, `app_display`, `app_feedback`, Iris,
`esp_mosaico_app_recovery`, GSP bundle/mirror components, NVS and logging.
`app_buddy_ble` depends on the vendored Buddy components under `third_party/`.

Verification by scope:

- Host UI: `python tests/run_sim_scenarios.py` and `mosaico.py project sim`.
- Firmware compile: activated ESP-IDF, `idf.py -D IDF_TARGET=esp32s31 build`.
- First real-device run (user-approved, 2026-12-24): system-update install, BLE
  pairing, live DSH data and touch Allow Once/Deny approvals passed; details and
  remaining Iris USB/stack observations are in
  [`../docs/real-device-test.md`](../docs/real-device-test.md).
- Second real-device run (2026-12-26, after the user asked to flash the large-type
  three-page UI): system-update succeeded, the new waiting screen rendered, BLE
  reconnected and the real DSH usage page appeared. See
  [`../docs/real-device-test-2026-12-26.md`](../docs/real-device-test-2026-12-26.md).
- v1.1.1 adds BMI270 auto-rotate using the official Vibe Mode presenter path
  and raw-axis mapping; the panel and touch were confirmed upright by the user
  in the official upright pose. See [`../docs/imu-auto-rotate.md`](../docs/imu-auto-rotate.md).
- v1.2.0 adds the BQ27220 top-bar battery gauge and approval-arrival haptic +
  chime. On device the gauge read 100 %, motor/ES8311 initialized, and the user
  confirmed the cue while page turns and allow/deny stayed silent.
  See [`../docs/feedback-and-battery.md`](../docs/feedback-and-battery.md).
- v1.3.0 adds the AI-key sleep/wake toggle (`app_controls`, sleep layer); a new
  live approval while asleep auto-wakes the screen before the cue. See
  [`../docs/ai-key-sleep.md`](../docs/ai-key-sleep.md).
- v1.4.0 adds the swipe-down Settings drawer (brightness 20..100, arrival
  haptics/sound toggles) backed by `app_settings` NVS and the brightness
  display-lifecycle queue. See [`../docs/settings.md`](../docs/settings.md).
- Do not install to a board again, or change the DSH profile, without the user's
  explicit approval.
