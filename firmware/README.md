# Firmware — ESP Buddy for ESP-Mosaico v1.3.0

Prebuilt firmware for **ESP-Mosaico** (ESP32-S31, 480×480 CO5300 touch, Iris
USB). **v1.3.0** adds **AI-key screen sleep/wake**:

- Short press AI key (GPIO7): screen on → pure-black sleep layer with dim
  `按 AI 键点亮` hint; press again → wake and restore the previous page.
- While asleep all interactive layers are hidden and touch is ignored; BLE,
  IMU auto-rotate, battery gauge and approval feedback keep running.
- A new live approval while asleep **auto-wakes the screen**, shows the prompt
  and plays the existing two-pulse haptic + three-note chime.
- No MCU deep sleep, no brightness/auto-timeout, no touch-wake, no long-press
  or page-turn key action.

It also contains the v1.2.0 **BQ27220 top-bar battery** (normal `82%`, green
`充电 76%`, red `低电 12%` at ≤20 % on battery, `--` unavailable) and
**approval-arrival haptic + chime** (only new live prompts; page turns do not
vibrate; allow/deny make no sound), plus v1.1.1 official Vibe Mode
presenter-rotation IMU auto-rotate.

The binaries are attached to the GitHub Release
[**v1.3.0**](https://github.com/PhangHe/esp-buddy-mosaico/releases/tag/v1.3.0)
instead of being committed to the source tree (the project's pre-commit policy
rejects build outputs). This folder versions the manifest/checksums;
`firmware/*.bin` and `firmware/*.irisfw` are git-ignored local copies.

| Release asset | Bytes | What it is |
|---|---:|---|
| [esp-buddy-mosaico-v1.3.0.irisfw](https://github.com/PhangHe/esp-buddy-mosaico/releases/download/v1.3.0/esp-buddy-mosaico-v1.3.0.irisfw) | 2,001,041 | Self-contained ESP-Iris system-update bundle (application + `ui_apps` + partition table). **Use this to install.** |
| [esp-buddy-mosaico-v1.3.0.bin](https://github.com/PhangHe/esp-buddy-mosaico/releases/download/v1.3.0/esp-buddy-mosaico-v1.3.0.bin) | 2,257,680 | `ota_0` application image (written at 0x210000). |
| [esp-buddy-mosaico-v1.3.0-ui_apps.bin](https://github.com/PhangHe/esp-buddy-mosaico/releases/download/v1.3.0/esp-buddy-mosaico-v1.3.0-ui_apps.bin) | 869,008 | Deployable GSP bundle with the three-page UI, battery labels, sleep layer, RLE CJK fonts and icons (written at 0xf00000). |
| [SHA256SUMS.txt](https://github.com/PhangHe/esp-buddy-mosaico/releases/download/v1.3.0/SHA256SUMS.txt) | — | SHA-256 sums for the three files; the same file is versioned here. |

SHA-256: `.bin` `aaac0bda…b536d`, `ui_apps.bin` `538ad1c1…dbbf35f`,
`.irisfw` `7b485126…5c0f1e` (see `SHA256SUMS.txt` for full values).

## Install

Download the `.irisfw` from the release above into this `firmware/` folder (or
anywhere), then from the root of an `esp-mosaico-vibe` workspace that contains
this repository at `projects/buddy`, with the board connected over USB and
ESP-Iris available:

```powershell
python mosaico.py iris system-update `
  --bundle projects/buddy/firmware/esp-buddy-mosaico-v1.3.0.irisfw
```

`--bundle` cannot be combined with `--project` or `--skip-build`. If the device
data link is not ready, power-cycle it or run `iris restart` first.

If you prefer to rebuild from source, activate the workspace's pinned ESP-IDF
6.2, run `idf.py -D IDF_TARGET=esp32s31 build` in `projects/buddy`, then run
`mosaico.py iris system-update --project projects/buddy`. The device must already
have the ESP-Mosaico retained layout (`mosaico-retained-test-2m-v2`, 1 MiB
`ui_apps`); do not flash these files to a different board/partition layout.

Verify the download:

```powershell
Get-FileHash firmware\esp-buddy-mosaico-v1.3.0.irisfw -Algorithm SHA256
Get-Content firmware\SHA256SUMS.txt
```

## Verified state

- Installed and running 2026-12-26: `boot_id=17551654675912553480`,
  firmware mode `normal`, `app_version=1.3.0`. The user's three-part
  confirmation was on the identical-logic build `boot_id=6232313881005826334`;
  an astyle-only formatting rebuild was re-flashed as `1755…` and the
  `AI key ready` / init logs were re-verified.
- Boot logs: `app_controls: AI key ready (GPIO7, active low)`; repeated
  `AI key: screen sleep` / `AI key: wake screen` pairs; `haptic motor ready`,
  `ES8311 speaker ready`, `BQ27220 fuel gauge ready`; battery `100%`.
- **User-confirmed (all three)**: AI-key short press sleeps the screen and a
  second press wakes it to the previous page; touching the dark screen does not
  turn pages or approve a hidden prompt; a new approval while asleep auto-wakes
  the screen, shows the approval page and plays the arrival haptic+chime.
- 36 host orientation checks, **14/14 Host simulator scenarios** (including
  `asleep`, `battery_low`, `battery_charging`, `battery_invalid`),
  `gspc diagnose` 0 diagnostics, `idf.py` build success.
- Real DSH data, IMU auto-rotate and battery/approval feedback remain working;
  status screenshot [`../docs/screenshots/device-v130-status.png`](../docs/screenshots/device-v130-status.png),
  sleep screen [`../docs/screenshots/asleep.png`](../docs/screenshots/asleep.png).
- Details: [`../docs/ai-key-sleep.md`](../docs/ai-key-sleep.md),
  [`../docs/feedback-and-battery.md`](../docs/feedback-and-battery.md),
  [`../docs/hardware-audit-v1.2.md`](../docs/hardware-audit-v1.2.md).

Device BLE name: `DeepSeek-Mosaico`. Host plugin: `dsh-esp32-buddy` (Buddy protocol v2).
