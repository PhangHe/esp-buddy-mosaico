# third_party: Buddy protocol components

These two ESP-IDF components are copied **unmodified** from
[WayAero/esp32s3-buddy](https://github.com/WayAero/esp32s3-buddy) at commit
`47bf6b9e626e1174520a9a62d38144910af47c02` (`v0.5.0-rc.1-1-g47bf6b9`):

| Directory | Upstream path | Purpose |
|---|---|---|
| `esp_desktop_buddy` | `components/esp_desktop_buddy` | Buddy protocol v2: snapshot state, prompt lifecycle, permission replies, time sync event, command handlers |
| `esp_desktop_buddy_transport_ble` | `components/esp_desktop_buddy_transport_ble` | NimBLE peripheral, Nordic UART Service (NUS), MITM pairing with display-only passkey, bonding |

They are registered in the project root `CMakeLists.txt` through
`EXTRA_COMPONENT_DIRS`. ESP-IDF's component manager resolves their manifest
dependency on `espressif/cjson 1.7.19~2`; no upstream source patches are
applied. Keep local changes in the application components instead, or re-vendor
a reviewed upstream revision as a whole.

## License and provenance

- Upstream code is MIT licensed: see `LICENSE.esp32s3-buddy` (copy of
  `D:\esp32s3-buddy\LICENSE`). File-level SPDX notices are preserved.
- `THIRD_PARTY_NOTICES.esp32s3-buddy.md` is the upstream notices file copied
  from the same checkout; it covers material linked by the original firmware,
  including LVGL, fonts and Espressif components. Only the two directories above
  are included in this project; the rest of that firmware is not vendored.
- Source revision and copied file lists were verified against the checkout;
  `esp_desktop_buddy` and `esp_desktop_buddy_transport_ble` match upstream.
- The `SourceHanSansSC-Buddy.otf` subset and DejaVu fonts under
  `components/app_buddy/ui/fonts/` carry their own license files. The plugin
  icon under `components/app_buddy/ui/images/` comes from
  [WayAero/dsh-esp-buddy](https://github.com/WayAero/dsh-esp-buddy) at commit
  `81c7f5b52452a9591d83d1e18bd4e078833490e9` (MIT) and its license is copied
  beside the image.

## Protocol compatibility

The host plugin only speaks Buddy protocol v2 over BLE NUS. The current
DeepSeek Harness here is `0.3.0-rc.4`. Upstream `WayAero/dsh-esp-buddy` v0.5.1
targets DSH `0.2.0-rc.2`; the maintained fork
[elrondliu/dsh-esp32-buddy](https://github.com/elrondliu/dsh-esp32-buddy)
v0.6.0 targets DSH `^0.3.0-rc.2` and was checked to use the same protocol
version (`BUDDY_STATE_PROTOCOL_VERSION = 2`), snapshot fields, approval reply
format and BLE NUS transport. For the 2026-12-24 hardware run, that fork was
installed and enabled in the DSH `desktop` profile by the plugin manager (linked
from `D:\dsh-esp32-buddy`); it is not vendored in this repository. See
[`../docs/real-device-test.md`](../docs/real-device-test.md) for the observed
live data and approval results.
