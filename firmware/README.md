# Firmware — ESP Buddy for ESP-Mosaico v1.1.1

Prebuilt firmware for **ESP-Mosaico** (ESP32-S31, 480×480 CO5300 touch, Iris
USB). **v1.1.1** adds **BMI270 IMU auto-rotate** using the official Vibe Mode
presenter-rotation path: tilt/turn the board to rotate the display and touch
between 0/90/180/270°. The background remains the flat solid `#0B0F17` colour
from v1.0.0.

The binaries are attached to the GitHub Release
[**v1.1.1**](https://github.com/PhangHe/esp-buddy-mosaico/releases/tag/v1.1.1)
instead of being committed to the source tree (the project's pre-commit policy
rejects build outputs). This folder versions the manifest/checksums;
`firmware/*.bin` and `firmware/*.irisfw` are git-ignored local copies.

| Release asset | Bytes | What it is |
|---|---:|---|
| [esp-buddy-mosaico-v1.1.1.irisfw](https://github.com/PhangHe/esp-buddy-mosaico/releases/download/v1.1.1/esp-buddy-mosaico-v1.1.1.irisfw) | 1,922,310 | Self-contained ESP-Iris system-update bundle (application + `ui_apps` + partition table). **Use this to install.** |
| [esp-buddy-mosaico-v1.1.1.bin](https://github.com/PhangHe/esp-buddy-mosaico/releases/download/v1.1.1/esp-buddy-mosaico-v1.1.1.bin) | 2,105,184 | `ota_0` application image (written at 0x210000). |
| [esp-buddy-mosaico-v1.1.1-ui_apps.bin](https://github.com/PhangHe/esp-buddy-mosaico/releases/download/v1.1.1/esp-buddy-mosaico-v1.1.1-ui_apps.bin) | 863,440 | Deployable GSP bundle with the three-page UI, RLE CJK fonts and icons (written at 0xf00000). |
| [SHA256SUMS.txt](https://github.com/PhangHe/esp-buddy-mosaico/releases/download/v1.1.1/SHA256SUMS.txt) | — | SHA-256 sums for the three files; the same file is versioned here. |

## Install

Download the `.irisfw` from the release above into this `firmware/` folder (or
anywhere), then from the root of an `esp-mosaico-vibe` workspace that contains
this repository at `projects/buddy`, with the board connected over USB and
ESP-Iris available:

```powershell
python mosaico.py iris system-update `
  --bundle projects/buddy/firmware/esp-buddy-mosaico-v1.1.1.irisfw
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
Get-FileHash firmware\esp-buddy-mosaico-v1.1.1.irisfw -Algorithm SHA256
Get-Content firmware\SHA256SUMS.txt
```

## Verified state

- Installed and user-confirmed 2026-12-26: `boot_id=17890924548277905316`,
  firmware mode `normal`, `app_version=1.1.1`. The user confirmation was on
  the identical logic build `boot_id=14928279159882716580`; an astyle-only
  formatting rebuild was re-flashed as `178909…` and its boot logs again
  exercised the 270/90/0 rotations.
- **IMU auto-rotate confirmed on the panel**: device in the official upright
  pose (raw accel ≈ `(0.00, 0.95, 0.32)`) settles at presenter rotation 0; the
  user reported **画面和触摸都正常**. Logs show the four rotations exercised
  during boot: `raw (-1.10,-0.14,-0.24) → 270°`, `(0.97,0.11,0.20) → 90°`,
  `(0.04,1.07,0.30) → 0°`. The presenter path is used
  (`esp_display_presenter_set_rotation`), not BSP panel MADCTL.
- 36 host logic checks, 10/10 Host scenarios, `gspc diagnose` 0 diagnostics.
- Real DSH data and the three-page UI remain working; status screenshot:
  [`../docs/screenshots/device-v111-status.png`](../docs/screenshots/device-v111-status.png).
- UI screenshots showing `Buddy 1.1.1`:
  [`../docs/screenshots/connection.png`](../docs/screenshots/connection.png).
- Details, official source references and the direction-debug history:
  [`../docs/imu-auto-rotate.md`](../docs/imu-auto-rotate.md).

Device BLE name: `DeepSeek-Mosaico`. Host plugin: `dsh-esp32-buddy` (Buddy protocol v2).
