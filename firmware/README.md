# Firmware — ESP Buddy for ESP-Mosaico v1.0.0

Prebuilt, verified firmware for **ESP-Mosaico** (ESP32-S31, 480×480 CO5300 touch,
Iris USB). This is the **pure solid `#0B0F17` background** build of the large-type
three-page UI, flashed and checked on real hardware on 2026-12-26 18:22.

The binaries are attached to the GitHub Release
[**v1.0.0**](https://github.com/PhangHe/esp-buddy-mosaico/releases/tag/v1.0.0)
instead of being committed to the source tree (the project's own pre-commit
policy rejects build outputs). This folder versions the manifest/checksums;
`firmware/*.bin` and `firmware/*.irisfw` are git-ignored local copies.

| Release asset | Bytes | What it is |
|---|---:|---|
| [esp-buddy-mosaico-v1.0.0.irisfw](https://github.com/PhangHe/esp-buddy-mosaico/releases/download/v1.0.0/esp-buddy-mosaico-v1.0.0.irisfw) | 1,892,968 | Self-contained ESP-Iris system-update bundle (application + `ui_apps` + partition table). **Use this to install.** |
| [esp-buddy-mosaico-v1.0.0.bin](https://github.com/PhangHe/esp-buddy-mosaico/releases/download/v1.0.0/esp-buddy-mosaico-v1.0.0.bin) | 2,052,400 | `ota_0` application image (written at 0x210000). |
| [esp-buddy-mosaico-v1.0.0-ui_apps.bin](https://github.com/PhangHe/esp-buddy-mosaico/releases/download/v1.0.0/esp-buddy-mosaico-v1.0.0-ui_apps.bin) | 863,760 | Deployable GSP bundle with the three-page UI, RLE CJK fonts and icons (written at 0xf00000). |
| [SHA256SUMS.txt](https://github.com/PhangHe/esp-buddy-mosaico/releases/download/v1.0.0/SHA256SUMS.txt) | — | SHA-256 sums for the three files; the same file is versioned here. |

## Install

Download the `.irisfw` from the release above into this `firmware/` folder (or
anywhere), then from an `esp-mosaico-vibe` workspace that contains this repository
at `projects/buddy`, with the board connected over USB and ESP-Iris available:

```powershell
python mosaico.py iris system-update --project projects/buddy `
  --bundle firmware/esp-buddy-mosaico-v1.0.0.irisfw
```

`--bundle` reuses this exact verified `.irisfw` instead of rebuilding. If you
prefer to rebuild from source, activate the workspace's pinned ESP-IDF 6.2, run
`idf.py -D IDF_TARGET=esp32s31 build` in `projects/buddy`, then run
`mosaico.py iris system-update --project projects/buddy`. The device must already
have the ESP-Mosaico retained layout (`mosaico-retained-test-2m-v2`, 1 MiB
`ui_apps`); do not flash these files to a different board/partition layout.

Verify the download:

```powershell
Get-FileHash firmware\esp-buddy-mosaico-v1.0.0.irisfw -Algorithm SHA256
Get-Content firmware\SHA256SUMS.txt
```

## Verified state

- `boot_id=6402614643915346717`, firmware mode `normal`, app `1.0.0`.
- Real device screenshot: [`../docs/screenshots/device-solid-final.png`](../docs/screenshots/device-solid-final.png)
  (connection page `已连接 / 已绑定 / 已同步`, real DSH data 462M tokens, 68% context).
- Host simulator 10/10 scenarios, `gspc diagnose` 0 diagnostics, `a8_rle` bundle.
- Details, hashes and remaining verification items:
  [`../docs/real-device-test-2026-12-26.md`](../docs/real-device-test-2026-12-26.md).

Device BLE name: `DeepSeek-Mosaico`. Host plugin: `dsh-esp32-buddy` (Buddy protocol v2).
