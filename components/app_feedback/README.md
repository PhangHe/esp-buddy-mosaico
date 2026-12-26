# app_feedback

Device-local battery display and the **approval-arrival** haptic/audio cue for
ESP Buddy v1.2.0+. All three peripherals are optional: failures are logged and
never block BLE, touch, display or rotation.

## Behavior

- **Only a new pending approval prompt** triggers feedback: two 90 ms vibration
  pulses (70 ms gap) plus a synthesized C6–E6–G6 three-note chime (440 ms,
  ES8311 → NS4150B → speaker). Page turns, allow, deny, disconnects and prompt
  updates do not play anything; there is deliberately no page-turn haptic.
- The prompt is tracked by id in `app_buddy_ble.c` and must be connected,
  `has_state`, live and `prompt_active`. A stale prompt does not fire until it
  becomes live; a reopened prompt id does not repeat the cue. Clearing the
  prompt resets tracking so the next prompt fires again.
  From v1.3.0, if the AI-key sleep layer is active when a new live prompt
  arrives, the adapter wakes the screen first so the prompt is visible.
- **Battery** (BQ27220, I2C 0x55): initializes in its own task, reads SOC and
  current every 10 s, and publishes `{valid, percent, charging}`. `charging` is
  `current_ma > 0`, matching official Vibe Mode. The UI top bar shows:
  - `82%` normally;
  - `充电 76%` (green) when charging;
  - `低电 12%` (red) when on battery and SOC ≤ 20 %;
  - `--` when the gauge is unavailable.
  Low battery is display-only (no sound/haptic). Threshold lives in
  `app_buddy.c` (`BATTERY_LOW_PERCENT`).
- **User switches (v1.4.0)**: before each cue the task reads `app_settings`:
  `haptics=false` suppresses the motor pulses, `sound=false` skips opening /
  writing the speaker. Both off logs `approval cue skipped`; the cue still
  consumes the queued event. The switches only affect approval arrivals;
  page turns, allow and deny remain silent/haptic-free.
- Approvals arrived during audio/haptic setup stay queued (queue depth 4).

## Hardware

- Vibration motor: GPIO8, BSP `bsp_motor_init()` / `bsp_motor_set()` (PWM).
- Audio: BSP `bsp_audio_codec_speaker_init()` (ES8311 I2C 0x19, NS4150B PA
  GPIO45). The chime is generated on the fly as 48 kHz/16-bit stereo PCM; no
  audio asset is added to the 1 MiB `ui_apps` bundle. Volume is 65 %.
- Fuel gauge: BSP `bsp_battery_init()` / `bsp_battery_read()`. The BSP's
  interim CEDV profile was characterized on 80 mAh cells; this board has a
  65 mAh cell, so treat the percentage as an estimate until a profile matches
  the cell.

## Tasking

`app_feedback_start()` creates:

- `app_feedback_cue` (8 KiB stack, priority 3): initializes motor + speaker,
  then blocks on a one-byte queue; `app_feedback_approval_arrived()` is
  non-blocking and safe from the GSP timer callback.
- `app_feedback_batt` (6 KiB stack, priority 2): BQ27220 init/read loop with a
  30 s retry if init fails and 10 s reads after success.

`app_feedback_power_get()` copies the snapshot under a spinlock and is called
by `app_buddy_ble.c`'s 10 Hz UI tick. UI writes remain on the GSP render task.

## Verification

- Host simulator: `dashboard` (82 % normal), `battery_low` (12 %), `battery_charging`
  (76 % charging), `battery_invalid` (`--`), `asleep` and all other scenarios pass
  (16/16).
- Hardware: installation and real cue confirmation are recorded in
  `docs/real-device-test-2026-12-26.md` and `docs/feedback-and-battery.md`.
- Known limits: no brightness/screen-timeout changes in this release; no
  allow/deny or page-turn sounds; no low-battery sound; no user-adjustable
  volume; no BMM150/NAND/Wi-Fi additions.
