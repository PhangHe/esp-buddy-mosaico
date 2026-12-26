# app_controls

Device-only AI-key control for the screen sleep toggle (v1.3.0).

## Responsibility

`app_controls_start(ui, controller)` configures the AI button (`BSP_BUTTON_AI_GPIO`,
GPIO7, active low, pull-up) and registers one 20 ms GSP timer. A 40 ms debounced
**press edge** toggles the controller's black sleep layer:

- awake → asleep: hide every interactive layer and show `sleep_layer` (black +
  dim `按 AI 键点亮` hint);
- asleep → awake: hide `sleep_layer` and restore the latest main/prompt/waiting/
  pairing/result layer.
- The timer callback runs on the GSP render task, so it calls
  `app_buddy_set_screen_asleep()` without cross-task races. Releasing the key
  never toggles; holding it from boot does not toggle until released and
  pressed again.
- The sleep toggle is **display sleep**, not MCU deep sleep: GSP, BLE, IMU,
  BQ27220 and approval feedback keep running. Touch is blocked by hiding all
  interactive layers; controller callbacks also guard `main_visible` and
  `prompt_interactive` while asleep.
- A new live approval while asleep auto-wakes the screen in `app_buddy_ble.c`
  before showing the prompt and playing the arrival cue.
- Failure to configure GPIO or allocate the timer is returned to `main`, which
  logs a warning and continues without the AI-key toggle. No other button
  actions, long press, brightness or auto-timeout are implemented.

## Files / API

- `include/app_controls.h`: `esp_err_t app_controls_start(esp_gsp_handle_t ui,
  app_buddy_handle_t controller);`
- `app_controls.c`: GPIO poll, debounce, timer callback.
- Depends on `app_buddy` (new `app_buddy_set_screen_asleep` /
  `app_buddy_screen_asleep` APIs), `esp-gsp` timers, and BSP button pin macros.
  `main` calls it after `app_buddy_create()` and `app_feedback_start()`; the
  BSP button library is not initialized by this component.

## Verification

- Host: `tests/sim/asleep.json` (`BUDDY_DEMO_STAGE=asleep`) validates the sleep
  layer and hidden interactive layers; all 14 scenarios pass.
- Hardware (v1.3.0, user-confirmed): short press sleeps the screen and another
  press wakes it to the previous page; touch on the dark screen does not turn
  pages or approve; a new approval while asleep auto-wakes the screen and shows
  the prompt with the haptic+chime cue. See `docs/ai-key-sleep.md` and
  `docs/real-device-test-2026-12-26.md`.
