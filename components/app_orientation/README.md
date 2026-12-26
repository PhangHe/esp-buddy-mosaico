# app_orientation

Device-only **IMU auto-rotate** for ESP Buddy on the ESP-Mosaico (v1.2).
It reads the onboard Bosch BMI270 (I2C0 `0x69`) at 50 Hz and turns the
CO5300 display + CST9220 touch transform so the picture stays upright as the
board is tilted or turned.

Added in Buddy **v1.1.0** (2026-12-26). The pure estimator lives in
[`app_orientation_logic.c`](app_orientation_logic.c); BSP access and the task
are in [`app_orientation.c`](app_orientation.c). It has no ESP-IDF dependency
and is covered by host tests.

## Behavior

- **Upright / held at an angle** (`in-plane gravity ≥ 0.50 g`): the
  accelerometer gives the absolute orientation. A low-pass correction
  (`0.18` per 50 Hz sample) follows the device as it is turned.
- **Lying flat**: gravity carries no yaw, so the gyroscope Z rate is integrated
  (`theta -= gz · dt`) relative to the angle at which the board was last
  upright (or zero at boot). Turning a flat device on the desk therefore
  follows too.
- **Stability delay**: a new quadrant must be still (linear acceleration
  ≤ 0.17 g, gyro ≤ 15 dps) for **700 ms** before the display is rotated.
  Holding a quadrant does not repeat the command.
- **Shake**: an acceleration impulse (`| |a| - 1 g | > 0.45 g`) or very fast
  spin (> 500 dps) freezes the estimate and clears the candidate. A shake
  never changes orientation; the previous quadrant is kept and the next still
  placement is evaluated normally.
- **Snap to quadrant**: the nearest 90° step is selected. A resting diagonal
  placement selects the nearest of 0/90/180/270. Lying flat at boot is a valid
  starting point; that pose is the 0° reference until an upright pose gives an
  absolute angle.
- **Runtime display path**: the main task owns the display lifecycle. It takes
  the queued target and calls `app_display_rotate()`:
  `esp_gsp_esp_lcd_pause()` → `bsp_display_set_rotation()` (CO5300 MADCTL +
  touch transform) → `esp_gsp_esp_lcd_resume_paused()` → `esp_gsp_flush()`.
  This avoids MADCTL changes racing GSP's flush/TE path. Up to three attempts
  are made if GSP is briefly busy.
- **No UI state is reset**: the selected page, prompt/result layer and BLE
  connection remain intact; only the panel/touch orientation changes.

## Axes and BSP rotation direction

BSP and ESP-Mosaico-Claw document the BMI270 as mounted **90° clockwise
relative to the display**. Convert the sensor frame into the display frame:

```
display right  = +sensor Y      display up   = -sensor X      display out = +sensor Z
display gx     = +sensor gy     display gy   = -sensor gx     display gz  = +sensor gz
```

At rest in the normal upright pose the display-frame acceleration is
`(0, +1, 0) g`; face-up on a table is `(0, 0, +1) g`. The estimator's
`theta` is the device's clockwise rotation from that pose.

Bench calibration on the v1.2 board (2026-12-26) showed that after a 90°
clockwise device rotation, `BSP_DISPLAY_ROTATE_270` left the header on the
right edge, while `BSP_DISPLAY_ROTATE_90` made it upright. The BSP angle tracks
the device's clockwise rotation directly:

```
display rotation = theta
```

`bsp_display_set_rotation()` also applies the matching touch mirror/swap so
GSP's logical 480×480 touch coordinates stay aligned with the picture.

## API and threading

```c
esp_err_t app_orientation_start(void);
bool app_orientation_take_rotation(uint16_t *degrees, uint32_t timeout_ms);
```

- `app_orientation_start()` is called once from `app_main()` after display
  initialization. It initializes/starts the BMI270, creates a one-entry target
  queue and a 4 KiB, priority-3 task. Failure is non-fatal: the caller logs it
  and continues without auto-rotate.
- The orientation task never touches GSP or the panel. It only queues the
  target angle via `xQueueOverwrite`.
- `app_orientation_take_rotation()` blocks the main task; `app_main()` then
  calls `app_display_rotate()` and logs the result.
- BMI270 and touch share the mainboard I2C bus; both use the ESP-IDF I2C master
  bus driver. Touch reads happen in GSP's input path. Keep this in mind if
  changing sampling rates.
- The task logs its first raw sample, every settled orientation, a shake
  notice and a 5 s diagnostic line (`theta`, target, applied display rotation,
  accel and gyro) for field debugging.

## Tuning

All thresholds are in `app_orientation_default_config()`:

| Setting | Default | Meaning |
|---|---:|---|
| `accel_xy_min_g` | 0.50 g | trust gravity for absolute angle above this in-plane value |
| `accel_z_max_g` | 0.85 g | ignore accelerometer angle when more face-up/down than this |
| `accel_correction` | 0.18 / sample | gravity correction at 50 Hz |
| `shake_linear_g` | 0.45 g | linear impulse considered a shake |
| `shake_gyro_dps` | 500 dps | fast spin considered a shake |
| `rest_linear_g` | 0.17 g | rest gate for candidate timer |
| `rest_gyro_dps` | 15 dps | rest gate for candidate timer |
| `integrate_deadband_dps` | 1.5 dps | flat-mode gyro bias deadband |
| `stable_ms` | 700 ms | dwell before a new quadrant is accepted |

## Verification

- Pure estimator: `python tests/run_orientation_logic.py` (34 checks) covers
  upright quadrants, flat gyro turns, partial turns, shake rejection and
  near-boundary placement.
- Device: first v1.1.0 build detected four orientations and executed the GSP
  rotation path, but the direction was reversed (header on the right after a
  CW 90° turn). The mapping was flipped and re-flashed; a second physical
  confirmation is pending. Logs and evidence: `docs/imu-auto-rotate.md` and
  `docs/real-device-test-2026-12-26.md`.
- Known limits: only four 90° screen orientations (no free rotation /
  compass); flat mode is relative to boot or the last upright pose; face-down
  placement is not a usable viewing pose; there is no settings toggle yet;
  magnetometers and the vibration motor are not used by this feature.
