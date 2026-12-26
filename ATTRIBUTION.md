# Attribution and licenses

ESP Buddy for ESP-Mosaico is a port that combines existing projects with new
Mosaico-specific UI, Host simulation and integration code.

| Material | Origin | License / location |
|---|---|---|
| Buddy protocol core and BLE NUS transport | [WayAero/esp32s3-buddy](https://github.com/WayAero/esp32s3-buddy), commit `47bf6b9e626e1174520a9a62d38144910af47c02` | MIT. See `third_party/LICENSE.esp32s3-buddy`, `third_party/THIRD_PARTY_NOTICES.esp32s3-buddy.md`, and `third_party/README.md`. Copied unmodified into `third_party/`. |
| Buddy design, protocol model and original plugin artwork | [WayAero/dsh-esp-buddy](https://github.com/WayAero/dsh-esp-buddy), commit `81c7f5b52452a9591d83d1e18bd4e078833490e9` | MIT. `components/app_buddy/ui/images/plugin-icon.svg` is copied from this project; license at `components/app_buddy/ui/images/LICENSE.dsh-esp-buddy.txt`. |
| Host plugin used for live testing | [elrondliu/dsh-esp32-buddy](https://github.com/elrondliu/dsh-esp32-buddy) v0.6.0 (`b320635b…`), source checkout `D:\dsh-esp32-buddy` | MIT. Installed into the local DSH `desktop` profile for the 2026-12-24 hardware run; not vendored in this repository. |
| New ESP-Mosaico UI, controller, BLE adapter, Host backend, tests and docs | This project | Apache License 2.0; see [`LICENSE`](LICENSE). New source headers use `SPDX-License-Identifier: Apache-2.0`. |
| DejaVu Sans and DejaVu Sans Bold | DejaVu fonts, as supplied by the ESP-GSP template | Bitstream Vera / DejaVu license at `components/app_buddy/ui/fonts/DejaVuSans-LICENSE.txt`. |
| Source Han Sans SC (Regular + Bold subsets) | Adobe Source Han Sans (Regular via the LVGL built-in font directory in esp32s3-buddy; Bold from the Adobe `source-han-sans` release OTF) | SIL Open Font License 1.1 at `components/app_buddy/ui/fonts/SourceHanSansSC-LICENSE.txt`. Subset names `SourceHanSansSC-Buddy.otf` and `SourceHanSansSC-Buddy-Bold.otf`; they are not official Adobe releases. |
| Three-page layout reference | [DSH 状态桌面机 · ESP-Mosaico](https://mosaico.ai/zh-hans/software/a8sCjNbUfC7L), IDEA 200406 | MIT. Layout inspiration only (three pages, large status, footer pager); no code or image assets reused. |
| ESP-GSP, ESP-IDF, ESP-Mosaico BSP and utils | Managed dependencies / workspace submodules | Their own license files in the dependency checkouts and `managed_components/`. |

The Host simulator renders **deterministic demo data** (including sample Chinese
approval text) and marks the dashboard with a `SIM` badge; it is not a capture of
live DeepSeek Harness data. Live data arrives only over the real BLE transport.
