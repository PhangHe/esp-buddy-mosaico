# Firmware — ESP Buddy for ESP-Mosaico v1.1.0

Prebuilt firmware for **ESP-Mosaico** (ESP32-S31, 480×480 CO5300 touch, Iris
USB). **v1.1.0** adds **BMI270 IMU auto-rotate**: tilt/turn the board to rotate
the screen and touch orientation between 0/90/180/270°. The background remains
the flat solid `#0B0F17` colour from v1.0.0.

The binaries are attached to the GitHub Release
[**v1.1.0**](https://github.com/PhangHe/esp-buddy-mosaico/releases/tag/v1.1.0)
instead of being committed to the source tree (the project's pre-commit policy
rejects build outputs). This folder versions the manifest/checksums;
`firmware/*.bin` and `firmware/*.irisfw` are git-ignored local copies.

| Release asset | Bytes | What it is |
|---|---:|---|
| [esp-buddy-mosaico-v1.1.0.irisfw](https://github.com/PhangHe/esp-buddy-mosaico/releases/download/v1.1.0/esp-buddy-mosaico-v1.1.0.irisfw) | 1,938,146 | Self-contained ESP-Iris system-update bundle (application + `ui_apps` + partition table). **Use this to install.** |
| [esp-buddy-mosaico-v1.1.0.bin](https://github.com/PhangHe/esp-buddy-mosaico/releases/download/v1.1.0/esp-buddy-mosaico-v1.1.0.bin) | 2,130,336 | `ota_0` application image (written at 0x210000). |
| [esp-buddy-mosaico-v1.1.0-ui_apps.bin](https://github.com/PhangHe/esp-buddy-mosaico/releases/download/v1.1.0/esp-buddy-mosaico-v1.1.0-ui_apps.bin) | 863,760 | Deployable GSP bundle with the three-page UI, RLE CJK fonts and icons (written at 0xf00000). |
| [SHA256SUMS.txt](https://github.com/PhangHe/esp-buddy-mosaico/releases/download/v1.1.0/SHA256SUMS.txt) | — | SHA-256 sums for the three files; the same file is versioned here. |

## Install

Download the `.irisfw` from the release above into this `firmware/` folder (or
anywhere), then from an `esp-mosaico-vibe` workspace that contains this repository
at `projects/buddy`, with the board connected over USB and ESP-Iris available:

```powershell
python mosaico.py iris system-update --project projects/buddy `
  --bundle firmware/esp-buddy-mosaico-v1.1.0.irisfw
```

`--bundle` reuses this exact `.irisfw` instead of rebuilding. If you prefer to
rebuild from source, activate the workspace's pinned ESP-IDF 6.2, run
`idf.py -D IDF_TARGET=esp32s31 build` in `projects/buddy`, then run
`mosaico.py iris system-update --project projects/buddy`. The device must already
have the ESP-Mosaico retained layout (`mosaico-retained-test-2m-v2`, 1 MiB
`ui_apps`); do not flash these files to a different board/partition layout.

Verify the download:

```powershell
Get-FileHash firmware\esp-buddy-mosaico-v1.1.0.irisfw -Algorithm SHA256
Get-Content firmware\SHA256SUMS.txt
```

## Verified state

- Installed 2026-12-26: `boot_id=15031094739402044375`, firmware mode `normal`,
  `app_version=1.1.0`.
- **IMU auto-rotate** is active on the device (BMI270 @0x69, 50 Hz, logs
  `app_orientation`); 34 host logic checks pass. The first build confirmed
  orientation detection and GSP pause/rotate/resume logging, but the rotation
  **direction was reported wrong** (header landed on the right edge). The
  mapping was reversed (`display = device CW angle`) and this v1.1.0 build was
  flashed; the second physical-direction confirmation was deferred by the user.
  Treat the final direction as **pending one visual check**; see
  [`../docs/imu-auto-rotate.md`](../docs/imu-auto-rotate.md).
- Real DSH data and the three-page UI remain working; `app_version=1.1.0` and
  filesystem/BLE run normally. Status screenshot:
  [`../docs/screenshots/device-v110-status.png`](../docs/screenshots/device-v110-status.png).
- Host simulator 10/10 scenarios, `gspc diagnose` 0 diagnostics, `a8_rle` bundle.
- Candidate UI screenshots showing `Buddy 1.1.0`:
  [`../docs/screenshots/connection.png`](../docs/screenshots/connection.png).

Device BLE name: `DeepSeek-Mosaico`. Host plugin: `dsh-esp32-buddy` (Buddy protocol v2).
