# Buddy simulator scenarios

These GSP headless scenarios exercise the shared UI controller through the Host
demo backend. They verify callbacks, visibility, and timing; visual quality and
Chinese glyph coverage are checked from the captured PNGs.

## Run

From the project directory (`projects/buddy`) with the workspace's GSP tools
already cached:

```powershell
$env:PYTHONUTF8 = '1'
python tests\run_sim_scenarios.py
python tests\run_sim_scenarios.py --only dashboard,prompt_allow,auto_cycle
```

The runner resolves the pinned GSPC/simulator through the workspace
`submodule/esp-mosaico-utils/mosaico-tools/tools/gsp-sim/fetch_gspc.py`, builds
the Host backend in `build-sim/`, passes explicit tool paths to GSP's
`sim_bridge/run.py`, and writes each report/screenshot to
`build-sim/reports/<name>/`. It mirrors the same invocation used to produce the
committed images in [`../docs/screenshots/`](../docs/screenshots/).

Requirements: Node-free Windows workspace toolchain (w64devkit GCC for the Host
build) and the `espressif__esp-gsp` managed component. No board, BLE adapter, or
DSH profile is touched.

## Scenarios

| File | `BUDDY_DEMO_STAGE` | What it checks |
|---|---|---|
| `sim/dashboard.json` | *(default)* | Status page of the three-page UI: main layer, 工作中 label, one latest activity, SIM badge, no overlays. |
| `sim/pages.json` | *(default)* | Footer arrow tap → usage page, horizontal swipe → connection page, arrow states at both ends, page layers visible/hidden. |
| `sim/prompt_allow.json` | `prompt` | Full-screen approval layer and both buttons; `allow_once`; green result ring/title; return to main with `main_layer` visible. |
| `sim/prompt_deny.json` | `prompt` | `deny_once`; red result ring and 已拒绝; return to main. |
| `sim/prompt_long.json` | `prompt_long` | Long Chinese prompt wraps to five lines, ends in ellipsis and does not cover the approval buttons. |
| `sim/stale_prompt.json` | `stale_prompt` | A prompt with `live=false` is hidden; the status page shows 已离线 (STANDBY) and is not tappable. |
| `sim/context_over.json` | `context_over` | Tap to the usage page: used 250K in a 200K window keeps `125% · 250K / 200K`; only the bar is clamped. |
| `sim/battery_low.json` | `battery_low` | Top bar shows `低电 12%`; normal percent and charging labels hidden. |
| `sim/battery_charging.json` | `battery_charging` | Top bar shows `充电 76%`; normal percent and low labels hidden. |
| `sim/battery_invalid.json` | `battery_invalid` | Gauge unavailable: `battery_value` shows `--`, charging/low hidden. |
| `sim/asleep.json` | `asleep` | AI-key sleep state: `sleep_layer` visible, every interactive layer/page hidden. |
| `sim/settings.json` | *(default)* | Pull down top edge → Drawer open; horizontal swipe/tap underneath ignored; slider to 20 with `brightness_commit`; both switches off; swipe up → closed, still on the status page. |
| `sim/settings_prompt.json` | *(default)* | Open settings, wait for the simulated approval: Drawer auto-closes, prompt layer visible. |
| `sim/pairing.json` | `pairing` | Pairing layer, large 428 913 passkey card and title; waiting/main hidden. |
| `sim/waiting.json` | `waiting` | Waiting layer with 等待连接 title and 正在广播 pill; main hidden. |
| `sim/auto_cycle.json` | *(default)* | Automatic 2.5 s first prompt, allow, 3 s later a second prompt, deny, then a third prompt (long Chinese). Exercises the default demo timeline end to end (~15 s). |

The Host backend timeline is defined in
`components/app_buddy/host/platform_pc.c`; stages are selected by the
`BUDDY_DEMO_STAGE` environment variable. Other stages (`prompt`, `prompt_long`,
`stale_prompt`, `context_over`, `battery_low`, `battery_charging`,
`battery_invalid`, `asleep`, `pairing`, `waiting`) only change the initial
state; after that the normal timeline continues (for example, a pairing stage
advances to connecting and then to a simulated connected dashboard).
`pages` and `context_over` start on the status page; the scenarios use
`page_next_btn` (or a horizontal drag over the PageFlow) to reach usage/connection.

## Manual preview / interactive checks

From the workspace root:

```powershell
python mosaico.py project sim --project projects/buddy --interactive
```

Then use the simulator window/URL. To test the approval card immediately:

```powershell
$env:BUDDY_DEMO_STAGE = 'prompt'
python mosaico.py project sim --project projects/buddy --interactive
```

The Host backend is deterministic demo data, not live DSH data; the dashboard
shows a `SIM` badge. Real BLE data arrives only through `app_buddy_ble` on the
device. The scenarios check UI flow/page navigation and the Host demo state
machine; they remain the fast regression layer. The first hardware run
(2026-12-24) is recorded in [`../docs/real-device-test.md`](../docs/real-device-test.md);
the logic-review fixes in [`../docs/code-review-2026-12-24.md`](../docs/code-review-2026-12-24.md);
the large-type three-page redesign and second flash in
[`../docs/real-device-test-2026-12-26.md`](../docs/real-device-test-2026-12-26.md).
Scenario asserts are visibility/callback based; label text, passkey range,
reconnect-drop and stale-action-race paths are not all automated (see the review).

## IMU orientation logic (v1.1.1)

`python tests/run_orientation_logic.py` compiles
`components/app_orientation/app_orientation_logic.c` with
`tests/orientation_logic_test.c` using the host `gcc` and runs 36 checks:
official Vibe Mode raw-axis mapping (y>0→0, x>0→90, y<0→180, x<0→270), boot at
x<0 settling at 270, 300 ms dwell, flat hold, 1.7× dominant-axis hysteresis,
|z|<0.80 gate, candidate reset and jitter. It needs no ESP-IDF/BSP and writes
its executable to `build-sim/orientation_logic/`.

The hardware side (BMI270 reads, GSP pause/rotate/resume) is verified on the
device; see `docs/imu-auto-rotate.md` and `components/app_orientation/README.md`.

## Battery / approval feedback (v1.2.0)

The Host simulator sets `battery_valid/percent/charging` in
`platform_pc.c`; `dashboard` defaults to 82 % normal, while the three battery
stages above cover 12 % low, 76 % charging and invalid. The simulator cannot
play audio or vibrate, so the approval cue is verified on the device (see
`docs/feedback-and-battery.md`); its trigger only depends on a new live prompt
id in `app_buddy_ble.c`. `tests/run_sim_scenarios.py` now runs 16 scenarios.

## AI-key sleep layer (v1.3.0)

`BUDDY_DEMO_STAGE=asleep` (or `sim/asleep.json`) puts the shared controller in
the same `screen_asleep` state that the AI-key timer uses on device. The
scenario asserts `sleep_layer` is visible and main/waiting/prompt/result/page
layers are hidden. Hardware press/release debounce, touch blocking and the
approval auto-wake path are verified on the device; see
`docs/ai-key-sleep.md` and `components/app_controls/README.md`.

## Settings drawer (v1.4.0)

`sim/settings.json` drives the native GSP Drawer with coordinate drags from
the top edge, a horizontal drag across the drawer header, an empty-callback tap
where the main page's Next arrow sits, both toggles, a slider drag to the far
left endpoint, and an upward drag to close. Assertions cover the toggle/slider
properties, `brightness_commit` arg 20, and the status page still being active
after close. `sim/settings_prompt.json` waits for the automatic demo prompt
and asserts the drawer returns to 0 while the prompt layer appears.
Hardware brightness/NVS persistence and toggles suppressing the arrival cue
are verified on the device; see `docs/settings.md`.
