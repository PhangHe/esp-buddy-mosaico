# 电量显示与审批到达反馈（v1.2.0，2026-12-26）

v1.2.0 在 v1.1.1（官方 Vibe Mode presenter 自动旋转）之上加入两项设备本地功能：

1. **BQ27220 电量计**：顶栏常显电量，充电/低电有明确提示；
2. **审批到达反馈**：新审批到达时 **两下短震 + 三连提示音**。

按用户要求，**翻页不震动**，**允许/拒绝不播放提示音**；低电量也不发声/震动。
改动不触碰 IMU 自动旋转、BLE/审批逻辑、三页 UI 布局或 1 MiB `ui_apps` 预算。

## 1. 顶栏电量

| 状态 | 顶栏显示 | 条件 |
|---|---|---|
| 正常 | `82%`（MUTED） | 电量有效、未充电、SOC > 20% |
| 充电 | `充电 76%`（GREEN） | `current_ma > 0`（与官方 Vibe Mode 相同） |
| 低电 | `低电 12%`（红色 `#FF9B93`） | 未充电且 SOC ≤ 20% |
| 不可用 | `--` | BQ27220 未初始化/读取失败 |

- 顶栏位置：`ESP Buddy` 与时钟之间；SIM 预览时 `SIM` 徽标移到品牌右侧
  (`x=208`) 给电量留位置，真机无 SIM 徽标。
- 低电阈值的唯一定义在 `components/app_buddy/app_buddy.c`
  (`BATTERY_LOW_PERCENT=20`)；显示状态由 `app_buddy_apply()` 统一写 GSP。
- 充电检测：`bsp_battery_read()` 的 `current_ma > 0`。实测插 USB 时
  `+9 mA` 显示充电，随后满电/无充电电流读数为 `+0 mA` 正常显示百分比。
- 电量来源：`components/app_feedback` 的电池任务，后台初始化 BQ27220（I2C0
  0x55），之后每 **10 s** 读取一次；初始化失败每 30 s 重试。读取失败只会回到
  `--`，不阻塞 BLE/UI。
- **注意**：BSP 的临时 CEDV 参数按 80 mAh 电芯标定，而本机是 65 mAh 电芯；百分比
  是估算，等电池 profile 匹配后才精确。当前不显示电压/电流/温度。

## 2. 审批到达：两下短震 + 三连提示音

- 触发点：`app_buddy_ble.c` 的 `track_prompt_feedback()`，只在 **连接、有状态、
  状态 live、`prompt_active`、且有 prompt_id** 时，发现 **新的 prompt id** 才触发。
- 提示时序：马达 GPIO8（PWM）在 0–90 ms、160–250 ms 各脉冲一次；同时 ES8311 →
  NS4150B → 喇叭播放 440 ms 的 C6→E6→G6 三连音（48 kHz/16-bit 立体声，音量 65%）。
  声音由 `app_feedback.c` 实时合成，不增加 UI 包资源。
- 防重复：同一个 prompt id 的后续刷新/重开不重复；stale 状态不响，变 live 才响；
  prompt 清空/断开后重置，下一条新审批会再次提示。
- **明确不做**：翻页/滑动手势不震动；允许、拒绝、超时、断连不播放提示音；低电量
  不发声。`app_feedback_approval_arrived()` 是全项目唯一队列提示音的入口。
- 硬件初始化失败只记 warning：仍可使用设备其余功能。提示音/马达任务各自独立
  （8 KiB/3 优先级、6 KiB/2 优先级），不阻塞 UI 或 BLE。

## 3. 实机验证

- 固件：`app_version=1.2.0`、`boot_id=8088398229474131273`、`firmware_mode=normal`
  （用户实测确认时为 `4327544420366026791`；之后仅 astyle 格式化后重建复刷）。
- 启动日志：

  ```
  app_feedback: haptic motor ready (GPIO8)
  app_feedback: ES8311 speaker ready
  app_feedback: BQ27220 fuel gauge ready (I2C 0x55)
  app_feedback: battery: 100% 4195 mV +9 mA (charging)
  app_feedback: battery: 100% 4185 mV +0 mA
  ```

- 实机顶栏显示 `100%`（见 `screenshots/device-v120-status.png`、
  `screenshots/device-v120-usage.png`）；Host 预览覆盖 `82%` 正常、`充电 76%`、
  `低电 12%`、`--` 四种状态。
- **用户实测确认**：审批到达时有两下短震和三连提示音；翻页无震动，允许/拒绝
  无额外声音。用户回复“OK 这次可以了”。
  说明：设备日志缓冲在测试期间出现过缺口（`ESP-Iris: log buffer overflow` 类
  丢失），未能保留 `approval arrived` / `approval cue played` 行；功能确认以
  用户实机反馈为准。初始化日志与电量日志完整保留。
- 自动化：`tests/run_orientation_logic.py` 36 checks；`tests/run_sim_scenarios.py`
  **13/13**（新增 `battery_low`、`battery_charging`、`battery_invalid`）；
  `gspc diagnose` 0 条；`idf.py build` 成功。
- Host 截图：`battery_low.png`、`battery_charging.png`、`battery_invalid.png`；
  更新后的 `dashboard.png`、`usage.png`、`connection.png` 等。

## 4. 结构与资源

- 新组件：`components/app_feedback/`（`app_feedback_start`,
  `app_feedback_power_get`, `app_feedback_approval_arrived`）。
- `app_buddy_state_t` 新增 `battery_valid` / `battery_percent` /
  `battery_charging`；`app_buddy_ble.c` 在 10 Hz UI tick 填入并检测新审批 id。
- `main.c` 在 UI/controller 就绪后启动 `app_feedback_start()`；失败只告警。
- `tools/buddy_ui_generate.py`：新增 `battery_value`、`battery_charging`、
  `battery_low` 三个标签；SIM 徽标移位；连接页版本标签 `Buddy 1.2.0`；总对象
  116 个（原 113）。
- 资源：GSPB **867,408 B**（847.1 KiB）；`ui_apps.bin` **867,472 B**；
  距 1 MiB 上限余 **181,104 B（17.3%）**。`buddy.bin` 2,256,896 B；
  `buddy-system-update.irisfw` 1,999,345 B。
- 未改 `ui_apps` 分区；无新增图片/字体；仅新增两段中文状态字（充/电/低），沿用
  现有 24 px 动态中文字体子集与专用 `font_charset`。

## 5. 未做/限制

- 未做亮度、自动息屏、AI 键、麦克风、磁力计、NAND、Wi-Fi/Thread/USB Host；
  这些仍属“硬件未用”清单，见根 README 的硬件核对章节。
- 无音量/震动强度设置；无低电声音提示；低电 UI 不会闪烁。
- 电量计按 80 mAh profile 估算 65 mAh 电芯；无充电完成标志（以电流符号判断）。
- 马达和扬声器只在审批到达时使用；允许/拒绝/翻页保持静音且不震动。
