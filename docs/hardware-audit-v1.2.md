# ESP-Mosaico V1.2 硬件使用情况（Buddy v1.4.0 之后）

核对时间：2026-12-26 晚（v1.4.0 增加设置抽屉/亮度/震动/提示音开关后更新）。依据：官方 `esp-mosaico-vibe` 工作区固定 BSP
（`9221601`）、[官方 V1.2 用户指南](https://documentation.espressif.com/projects/esp-dev-kits/zh_CN/latest/esp32s31/esp-mosaico/user_guide.html)、
[ESP-Mosaico BSP features](https://github.com/esp-mosaico/esp-mosaico-bsp/blob/92216013548b15d39ee760a7fe7cd3d86a55f2f3/README.md#features)、
设备启动日志（`Hardware version: v1.2`）以及当前项目源码。

本机是 **CoreBoard/BaseBoard V1.2**，因此：
- V1.0 的可编程橙色 LED（GPIO3）和 3.3 V 电源 LED 已取消；
- V1.0 的 Codec 独立电源域（GPIO56）已取消；
- 充电灯是硬件指示灯（充电橙色、充满白色），软件不可控。
这些不算“未用”。

## 一、已用

| 硬件 | 当前用途 | 备注 |
|---|---|---|
| CO5300 480×480 QSPI 屏 + TE | GSP UI 三页 + 审批层 | 面板 MADCTL 保持 0，旋转由 presenter 处理 |
| CST9220 触摸 | 翻页、允许/拒绝 | 经 GSP 的 presenter 映射跟随旋转 |
| ESP32-S31 双核 320 MHz | 应用 | — |
| BLE LE（NimBLE） | Buddy NUS v2、配对、时间同步 | 未用 Wi‑Fi/Thread/Classic |
| 16 MB PSRAM | GSP 缓冲、screen mirror | — |
| 16 MB NOR flash | 固件、NVS、coredump、保留 Vibe Mode | 没有改分区表 |
| BMI270 加速度计 | 50 Hz 轮询、0/90/180/270 自动旋转 | 仅加速度；详见 IMU 文档 |
| BQ27220 电量计 | v1.2.0 顶栏电量/充电/低电 | 只读 SOC 与电流符号；10 s 周期 |
| 振动马达（GPIO8） | v1.2.0 审批到达两下短震 | 仅审批到达；翻页/允许/拒绝不震 |
| ES8311 + NS4150B + 喇叭 | v1.2.0 审批到达三连音 | 仅审批到达；允许/拒绝不响 |
| **AI 功能键（GPIO7）** | v1.3.0 短按切换息屏/唤醒；审批到达自动亮屏 | 仅做息屏开关；无长按/双击/翻页/确认等其它动作 |
| **设置抽屉 / 亮度和反馈开关** | v1.4.0 顶部下拉；亮度 20–100（CO5300 0x51）；到达震动/提示音开关 | 只保存这 3 项；键盘输入/音量/自动息屏等未做 |
| USB 2.0 HS Device（TinyUSB） | Iris 日志/截图/system-update CDC | 仅设备模式 |
| 电源/充电基础链路 | TP4057 充电、SAM8108 开关机、HUSB320 检测 | 应用只读电量计；未主动控制 |

## 二、部分使用

- **BQ27220**：只读 `state_of_charge` 与 `current_ma`；温度、电压、健康度、循环数未上屏；
  BSP 的临时 CEDV profile 按 80 mAh 标定，本机是 **65 mAh**，SOC 是估算；没有自己的
  电池 profile 标定/充电完成判定（充电 = `current_ma > 0`，同官方 Vibe Mode）。
- **BMI270**：只用加速度；**陀螺仪、共用传感器 INT（GPIO2）**未用；50 Hz 轮询而非中断。
- **ES8311**：只用扬声器 DAC + NS4150B；**麦克风 LMA2718B331** 与 ADC 输入未用。
- **振动马达**：只有审批到达一种模式；无强度/开关设置。
- **USB / HUSB320**：仅 USB 设备 CDC；**OTG Host、HID 触摸、UAC 音频、MSC 存储、
  Type-C 角色/对外 5 V 供电**没有用。官方 `usb_extend_screen` 示例走这条路线，但与
  Iris CDC 共存需要重新规划。
- **Wi‑Fi 6 / 802.15.4**：`sdkconfig` 里默认开着 Wi‑Fi 与 IEEE802154 配置，但应用没有
  `esp_wifi_init`/联网/Thread/Zigbee 逻辑；实际无线只走 BLE LE。
- **显示电源/亮度**：v1.4.0 已用 `bsp_display_brightness_set`（20–100，set 时
  GSP pause → set → resume → flush）；v1.3.0 的息屏是 AI 键切换的**纯黑 sleep 层**
  （隐藏全部交互层，挡住触摸；AMOLED 黑像素不发光），不是面板 Display Off/深睡。
  仍没有自动息屏超时、自动亮度、`bsp_display_off`/`bsp_display_enter_deep_standby`
  或触摸唤醒。
- **PSRAM/NOR**：正常使用，但 NOR 余量/NAND 没有做资源存储设计。

## 三、尚未使用

| 硬件/能力 | 当前状态 | 能做什么 / 注意 |
|---|---|---|
| **双 BMM150 磁力计**（0x11、0x12） | 完全未读 | 官方磁吸交互、吸附/分离、磁吸底座/翻盖检测；偏专属玩法，需 BSP magnetometer API 与阈值/标定。 |
| **128 MB SPI NAND** | 未初始化，`partitions.csv` 没有 NAND 分区 | 存提示音/语音资源、截图、离线记录；BSP 有 `mosaico_nand_storage`。当前 `ui_apps` 只剩 164,464 B，NAND 可放大资源。 |
| **ES8311 麦克风 / ADC** | 未初始化 | BSP 有 `bsp_audio_codec_microphone_init()`；可做语音输入/录音/环境音；属于语音链路大功能。 |
| **Wi‑Fi 6 / 802.15.4 Thread / Zigbee / 蓝牙 Classic** | 仅 BLE LE | HTTP/配网/OTA、多设备、Thread/Zigbee；当前 DSH 数据走 BLE，非必需。 |
| **USB OTG Host / HID / UAC / MSC / HUSB320** | 只做 USB Device CDC | 官方 `usb_extend_screen` 可做 USB 副屏/触摸/音频/存储；与 Iris 现有双 CDC 需协调。 |
| **左右扩展槽**（I2C1 GPIO0/1 + EEPROM 0x50/0x51 + 3.3 V/5 V） | 没枚举 EEPROM、没模块管理 | 可选模块：摄像头（仅左槽，OV3640/SC101IOT）、摇杆、多功能交互（触摸/按键/PIR/光敏/IR/RGB）、ToF、MLX90640 热成像、4 路继电器、8×8 WS2812 点阵。没插模块时不算损失。 |
| **自动息屏超时 / 自动亮度 / 深睡** | 亮度已可手动调；AI 键可手动息屏；无自动超时 | `bsp_display_off`、`bsp_display_enter_deep_standby`、`bsp_power_prepare_sleep`、环境光；65 mAh 电池下收益大。 |
| **陀螺仪 / 传感器中断** | 只用 accel 轮询 | 摇晃/翻转/敲击/运动唤醒；自动旋转本身不需要 gyro。 |
| **电源管理** | 只用供电/充电/电量计 | `bsp_power_set_shutdown`、`bsp_power_prepare_sleep`、`bsp_power_enter_deep_sleep`、VCC 3V3 轨控制未用；无低电自动关机。 |
| **背扩触点/UART/JTAG** | 仅出厂/调试可能用 | 调试串口/烧录；应用未用。 |

## 四、后续建议（未改代码）

1. **自动息屏超时**：AI 键手动息屏与亮度调节已做；GSP/BLE/IMU 仍在运行，下一步可
   参考官方 Vibe Mode 的 timeout（默认 180 s）自动息屏。
2. **电量精度**：为 65 mAh 电池确认/标定 BQ27220 profile；增加充电/充满/低电历史。
3. **AI 键扩展动作**（可选）：长按、双击、翻页、确认/拒绝——目前只有短按息屏切换。
4. **麦克风/语音**：语音提示或语音输入；需要应用层音频链路，工作量较大。
5. **NAND / 磁力计 / 扩展模块 / USB Host / Wi‑Fi**：等有明确使用场景再做，当前
   Buddy 的核心路径不依赖它们。
- 按用户要求，**翻页震动与允许/拒绝提示音已明确不做**，不属于待办遗漏。

## 五、参考日志（v1.4.0）

```
S31-Mosaico: Hardware version: v1.2 (variant=v1.2)
app_feedback: haptic motor ready (GPIO8)
app_feedback: ES8311 speaker ready
app_feedback: BQ27220 fuel gauge ready (I2C 0x55)
app_feedback: battery: 100% 4195 mV +9 mA (charging)
app_feedback: battery: 100% 4185 mV +0 mA
app_controls: AI key ready (GPIO7, active low): short press toggles screen sleep/wake
app_controls: AI key: screen sleep
app_controls: AI key: wake screen
esp_gsp: drawer gesture begin: ... open=0 ... / release ... commit=1
esp_gsp: drawer gesture begin: ... open=1 ... / release ... commit=1
S31-Mosaico-LCD: CO5300 brightness set to 53%
gsp_board: display brightness set to 53%
```

AI 键息屏/唤醒与自动亮屏细节见 [`ai-key-sleep.md`](ai-key-sleep.md)；电量/审批反馈
见 [`feedback-and-battery.md`](feedback-and-battery.md)；设置抽屉/亮度/开关见
[`settings.md`](settings.md)。

当前固件 v1.4.0（`app_version=1.4.0`、`boot_id=16000846468503903158`，
2026-12-26 晚/2026-12-27 00:00；用户确认时构建为 `12104239937020663336`，之后仅
astyle 格式化重建复刷；重启恢复用户保存的亮度 53%）。
