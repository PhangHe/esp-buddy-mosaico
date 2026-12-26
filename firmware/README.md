# Firmware — ESP Buddy for ESP-Mosaico v1.2.0

Prebuilt firmware for **ESP-Mosaico** (ESP32-S31, 480×480 CO5300 touch, Iris
USB). **v1.2.0** adds:

- **Battery indicator** in the top bar from the onboard **BQ27220** fuel gauge:
  normal percent, green `充电 NN%` while charging, red `低电 NN%` at ≤20 % on
  battery power, and `--` if the gauge is unavailable.
- **Approval-arrival feedback**: two short vibration pulses + a synthesized
  three-note chime (ES8311/NS4150B speaker) when a new approval prompt arrives.
  Page turns do not vibrate; allow/deny do not play sounds.
- Keeps **BMI270 IMU auto-rotate** (official Vibe Mode presenter path/baseline),
  the flat `#0B0F17` large-type three-page UI, BLE NUS Buddy v2, touch approvals,
  real DSH data and Iris USB.

The binaries are attached to the GitHub Release
[**v1.2.0**](https://github.com/PhangHe/esp-buddy-mosaico/releases/tag/v1.2.0)
instead of being committed to the source tree (the project's pre-commit policy
rejects build outputs). This folder versions the manifest/checksums;
`firmware/*.bin` and `firmware/*.irisfw` are git-ignored local copies.

| Release asset | Bytes | What it is |
|---|---:|---|
| [esp-buddy-mosaico-v1.2.0.irisfw](https://github.com/PhangHe/esp-buddy-mosaico/releases/download/v1.2.0/esp-buddy-mosaico-v1.2.0.irisfw) | 1,999,345 | Self-contained ESP-Iris system-update bundle (application + `ui_apps` + partition table). **Use this to install.** |
| [esp-buddy-mosaico-v1.2.0.bin](https://github.com/PhangHe/esp-buddy-mosaico/releases/download/v1.2.0/esp-buddy-mosaico-v1.2.0.bin) | 2,256,896 | `ota_0` application image (written at 0x210000). |
| [esp-buddy-mosaico-v1.2.0-ui_apps.bin](https://github.com/PhangHe/esp-buddy-mosaico/releases/download/v1.2.0/esp-buddy-mosaico-v1.2.0-ui_apps.bin) | 867,472 | Deployable GSP bundle with the three-page UI, battery labels, RLE CJK fonts and icons (written at 0xf00000). |
| [SHA256SUMS.txt](https://github.com/PhangHe/esp-buddy-mosaico/releases/download/v1.2.0/SHA256SUMS.txt) | — | SHA-256 sums for the three files; the same file is versioned here. |

The `.bin` / `.irisfw` SHA-256 values are listed in `SHA256SUMS.txt`
(`7cea33ba…8284c`, `85261d84…dbb37`, `9ce4f7ed…e97001`).

## Install

Download the `.irisfw` from the release above into this `firmware/` folder (or
anywhere), then from the root of an `esp-mosaico-vibe` workspace that contains
this repository at `projects/buddy`, with the board connected over USB and
ESP-Iris available:

```powershell
python mosaico.py iris system-update `
  --bundle projects/buddy/firmware/esp-buddy-mosaico-v1.2.0.irisfw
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
Get-FileHash firmware\esp-buddy-mosaico-v1.2.0.irisfw -Algorithm SHA256
Get-Content firmware\SHA256SUMS.txt
```

## Verified state

- Installed and running 2026-12-26: `boot_id=8088398229474131273`,
  firmware mode `normal`, `app_version=1.2.0`. The user confirmation of the
  approval cue was on the identical-logic build `boot_id=4327544420366026791`;
  an astyle-only formatting rebuild was re-flashed as `8088…` and the init and
  battery logs were re-verified.
- **Battery gauge confirmed on device**: BQ27220 online (`0x55`, 4195 mV, 100 %,
  initial +9 mA charging → later +0 mA); top-bar shows `100%`; hardware logs:
  `BQ27220 fuel gauge ready`, `haptic motor ready (GPIO8)`,
  `ES8311 speaker ready`.
- **Approval-arrival cue user-confirmed**: two short vibration pulses plus the
  three-note chime on a new approval. User also confirmed page turns do not
  vibrate and allow/deny do not make sounds. The cue is only queued for a new
  live prompt id and does not repeat for the same prompt.
- 36 host orientation checks, **13/13 Host simulator scenarios** (including
  `battery_low`, `battery_charging`, `battery_invalid`), `gspc diagnose` 0
  diagnostics, `idf.py` build success.
- Real DSH data and IMU auto-rotate remain working; status screenshot:
  [`../docs/screenshots/device-v120-status.png`](../docs/screenshots/device-v120-status.png),
  usage screenshot:
  [`../docs/screenshots/device-v120-usage.png`](../docs/screenshots/device-v120-usage.png).
- UI screenshots showing `Buddy 1.2.0` and the battery states are in
  [`../docs/screenshots/`](../docs/screenshots/); details:
  [`../docs/feedback-and-battery.md`](../docs/feedback-and-battery.md).

Device BLE name: `DeepSeek-Mosaico`. Host plugin: `dsh-esp32-buddy` (Buddy protocol v2).
