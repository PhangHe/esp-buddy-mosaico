# app_orientation

Device-only **IMU auto-rotate** for ESP Buddy on ESP-Mosaico (v1.2). It reads the
onboard Bosch BMI270 (I2C0 `0x69`) at 50 Hz and rotates the display + touch
through the **ESP display presenter**, following the official Vibe Mode
implementation.

Reworked in **v1.1.1** (2026-12-26) after reviewing the official Vibe Mode
source: rotation happens inside `esp_display_presenter`, not by changing CO5300
MADCTL via the BSP. The CO5300 stays at rotation 0.

## Behavior (official Vibe Mode rule)

Raw BMI270 acceleration, no coordinate remap:

| Raw accelerometer | Presenter rotation |
|---|---:|
| `y > 0` | **0°** (official upright) |
| `x > 0` | 90° |
| `y < 0` | 180° |
| `x < 0` | 270° |

- Read only when `|z| < 0.80` (device standing/tilted, not flat).
- The chosen in-plane axis must dominate the other by **1.7×**; otherwise hold.
- A new candidate must stay unchanged for **300 ms**; otherwise hold.
- Flat on a table or diagonal placements keep the last orientation; there is
  **no gyro tracking** (official Vibe Mode behavior).
- No explicit touch gate yet: GSP's input path is internal, unlike Vibe Mode's
  own `vibe_device_policy`. Rotation only happens after 300 ms of still
  placement; adding a GSP-level input gate remains a possible refinement.
- A settle/rotation does not reset Buddy state (page, prompt, BLE link).

This is the **same mapping as official `vibe_device.c`**, with no extra offset.
Earlier v1.1.0 drafts assumed Buddy's logical 0° was the boot pose (raw x<0)
and later added a +90° offset; a bench test at raw y>0 with presenter 90° put
the header on the right edge, confirming the direct official mapping is correct.

## Rotation path (official presenter path)

`app_display_init()` creates one `esp_display_presenter` from the BSP display
target and passes it through `esp_gsp_esp_lcd_config_t.presenter` (GSP borrows
it; the display target is ignored by GSP in that mode). `app_display_rotate()`
does, on the display lifecycle task:

1. `esp_gsp_esp_lcd_pause()` — stop GSP frames and drain presenter fences;
2. `esp_display_presenter_quiesce()`;
3. `esp_display_presenter_set_rotation(presenter, degrees)` — updates the
   logical-to-physical pixel transform and the touch mapping together;
4. `esp_gsp_esp_lcd_resume_paused()` — GSP redraws a full frame;
5. `esp_gsp_flush()`.

It never calls `bsp_display_set_rotation()`; the CO5300 MADCTL and BSP touch
transform stay at rotation 0. GSP's touch adapter (`esp_gsp_esp_lcd.c`) maps
points through `esp_display_presenter_map_point`, so the present rotation is
applied to touch input as well. This matches Vibe Mode's comment: *“Rotation
stays inside the presenter so transfer and touch transforms share one
orientation. Do not additionally rotate the physical panel.”*

The main task remains the single display lifecycle owner: the orientation task
only queues a target angle; `app_main()` takes it and calls
`app_display_rotate()` with up to three attempts.

## API

```c
esp_err_t app_orientation_start(void);
bool app_orientation_take_rotation(uint16_t *degrees, uint32_t timeout_ms);
```

`app_orientation_start()` initializes/starts the BMI270 and creates a 4 KiB,
priority-3 task and one-slot queue. Failure is non-fatal; the app continues
without auto-rotate. The task logs the first raw sample, every settled
orientation, and a 5 s raw-accel/current/candidate line.

The pure estimator (`app_orientation_logic.c`) has no ESP-IDF dependency:
`app_orientation_logic_update(state, config, ax, ay, az, now_ms, &rotation)`
returns true only when a new settled rotation is accepted. Config defaults:
`upright_z_max=0.80`, `dominant_ratio=1.7`, `stable_ms=300`.

## Verification

- `python tests/run_orientation_logic.py`: **36 checks, 0 failures** — initial
  official upright and official-270 boot pose, all four quadrants, 300 ms
  dwell, flat hold, dominant-axis hysteresis, |z| gate, candidate reset and
  jitter.
- Bench logs (2026-12-26): presenter created (`contract=PARTITION
  endpoint=te_compose mode=te_compose`); `presenter: runtime rotation=90`;
  `gsp_board: presenter rotation set to 90 deg (panel + touch transform)`;
  `mosaico_buddy: screen rotated to 90 deg`. No CO5300 rotation call.
- First presenter test with the +90 offset at raw `y>0` put the header on the
  right edge. The offset was removed and the build re-flashed; final visual
  confirmation is recorded in `docs/imu-auto-rotate.md`.
- Known limits: four 90° steps only, flat holds last orientation, no settings
  toggle, no gyro/magnetometer, no GSP input gate yet. Iris screenshots show
  the logical pre-panel buffer and cannot verify physical orientation.
