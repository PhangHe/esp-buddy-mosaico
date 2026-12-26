# Firmware — ESP Buddy for ESP-Mosaico v1.4.0

Prebuilt firmware for **ESP-Mosaico** (ESP32-S31, 480×480 CO5300 touch, Iris
USB). **v1.4.0** adds the swipe-down **Settings drawer**:

- From any of the three main pages, drag down from the top edge to slide the
  Settings sheet in; drag up to close and return to the same page.
- **Display brightness** slider 20–100% (default 80%): live preview while
  dragging, saved on release, restored after reboot through the serialized
  GSP pause → CO5300 0x51 → resume/flush display-lifecycle path.
- **Arrival vibration** and **arrival sound** switches: independently gate the
  approval-arrival two-pulse haptic and three-note chime. Page turns remain
  haptic-free; allow/deny remain silent; low battery remains silent.
- Settings auto-save in the app's own NVS namespace `buddy_settings` (Vibe
  Mode's `vibe_prefs`/`sysmeta` are untouched). The open sheet disables
  underlying PageFlow swipes/taps; a new approval closes it and shows the
  prompt; an AI-key sleep layer covers it and top-edge pull is disabled asleep.

It also keeps the v1.3.0 **AI-key screen sleep/wake** (pure-black sleep layer,
approval auto-wake), v1.2.0 **BQ27220 top-bar battery** (normal `82%`, green
`充电 76%`, red `低电 12%` at ≤20 % on battery, `--` unavailable), **approval
arrival haptic + chime** (only new live prompts) and v1.1.1 official Vibe Mode
presenter-rotation **IMU auto-rotate**.

The binaries are attached to the GitHub Release
[**v1.4.0**](https://github.com/PhangHe/esp-buddy-mosaico/releases/tag/v1.4.0)
instead of being committed to the source tree (the project's pre-commit policy
rejects build outputs). This folder versions the manifest/checksums;
`firmware/*.bin` and `firmware/*.irisfw` are git-ignored local copies.

| Release asset | Bytes | What it is |
|---|---:|---|
| [esp-buddy-mosaico-v1.4.0.irisfw](https://github.com/PhangHe/esp-buddy-mosaico/releases/download/v1.4.0/esp-buddy-mosaico-v1.4.0.irisfw) | 2,013,300 | Self-contained ESP-Iris system-update bundle (application + `ui_apps` + partition table). **Use this to install.** |
| [esp-buddy-mosaico-v1.4.0.bin](https://github.com/PhangHe/esp-buddy-mosaico/releases/download/v1.4.0/esp-buddy-mosaico-v1.4.0.bin) | 2,264,480 | `ota_0` application image (written at 0x210000). |
| [esp-buddy-mosaico-v1.4.0-ui_apps.bin](https://github.com/PhangHe/esp-buddy-mosaico/releases/download/v1.4.0/esp-buddy-mosaico-v1.4.0-ui_apps.bin) | 884,112 | Deployable GSP bundle with the three-page UI, settings drawer, battery labels, sleep layer, RLE CJK fonts and icons (written at 0xf00000). |
| [SHA256SUMS.txt](https://github.com/PhangHe/esp-buddy-mosaico/releases/download/v1.4.0/SHA256SUMS.txt) | — | SHA-256 sums for the three files; the same file is versioned here. |

SHA-256: `.bin` `0620f14b9e20fd8dbec9d5a250f2a23489912d79e0728d7c15e9f08f89ec8a10`,
`ui_apps.bin` `b8b7ccdce6d8ef77270b9eb4aa0b6a3302cfda9c8a5608cd20c817301612b768`,
`.irisfw` `a6a43053b8f13539bbbdcd1d066ddfe70a6c59cc4fc77309072fb1fcf7870b28`
(see `SHA256SUMS.txt`).

## Install

Download the `.irisfw` from the release above into this `firmware/` folder (or
anywhere), then from the root of an `esp-mosaico-vibe` workspace that contains
this repository at `projects/buddy`, with the board connected over USB and
ESP-Iris available:

```powershell
python mosaico.py iris system-update `
  --bundle projects/buddy/firmware/esp-buddy-mosaico-v1.4.0.irisfw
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
Get-FileHash firmware\esp-buddy-mosaico-v1.4.0.irisfw -Algorithm SHA256
Get-Content firmware\SHA256SUMS.txt
```

## Verified state

- Installed and running 2026-12-26 late / 2026-12-27 00:00: final formatting
  rebuild `boot_id=16000846468503903158`, `firmware_mode=normal`,
  `app_version=1.4.0`, `reset_reason=3`. The user's hands-on confirmation was
  on the identical-logic build `boot_id=12104239937020663336`; pre-commit
  astyle only re-indented two continuation lines, then the build was rebuilt
  and re-flashed. Startup log after the final flash:
  `gsp_board: display brightness set to 53%`, proving the user's saved
  non-80% brightness survived NVS across the reflash.
- **User-confirmed (all items)**: top-edge pull opens Settings from each main
  page and swipe-up closes it back to the original page; dragging brightness
  changes the label and real panel brightness and persists after reboot;
  arrival-vibration off → new approval only chimes; arrival-sound off → only
  vibrates; both off → neither; switch states persist after reboot; a new
  approval while Settings is open closes the sheet and shows the prompt page.
- Logs: Drawer `gesture begin/release` pairs `open=0→1` and `open=1→0`;
  `CO5300 brightness set to 80%` + `gsp_board: display brightness set to 80%`
  on the confirmed build (and `53%` on the final build); `AI key ready (GPIO7,
  active low)`, `haptic motor ready (GPIO8)`, `ES8311 speaker ready`,
  `BQ27220 fuel gauge ready (I2C 0x55)`, battery `100%`.
- 36 host orientation checks, **16/16 Host simulator scenarios** (adds
  `settings` and `settings_prompt`; `asleep` now also asserts top-edge pull
  does not open Settings while asleep), `gspc diagnose` 0 diagnostics,
  `idf.py` build success, pre-commit all pass.
- Real DSH data, IMU auto-rotate, battery and approval feedback remain working.
  Screenshots: [`../docs/screenshots/device-v140-status.png`](../docs/screenshots/device-v140-status.png),
  [`../docs/screenshots/settings.png`](../docs/screenshots/settings.png),
  [`../docs/screenshots/settings-changed.png`](../docs/screenshots/settings-changed.png),
  [`../docs/screenshots/settings-prompt.png`](../docs/screenshots/settings-prompt.png),
  [`../docs/screenshots/device-v140-sleep.png`](../docs/screenshots/device-v140-sleep.png).
- Details: [`../docs/settings.md`](../docs/settings.md),
  [`../docs/real-device-test-2026-12-26.md`](../docs/real-device-test-2026-12-26.md),
  [`../docs/ai-key-sleep.md`](../docs/ai-key-sleep.md),
  [`../docs/feedback-and-battery.md`](../docs/feedback-and-battery.md),
  [`../docs/hardware-audit-v1.2.md`](../docs/hardware-audit-v1.2.md).

## Known limits

- No auto screen timeout, auto brightness, touch-wake or MCU deep sleep.
- Settings contains only brightness, arrival vibration and arrival sound; no
  volume, haptic strength or language settings.
- Brightness preview uses GSP pause/resume; a brief full redraw can be visible
  while dragging. The released value is always applied.

Device BLE name: `DeepSeek-Mosaico`. Host plugin: `dsh-esp32-buddy` (Buddy protocol v2).
