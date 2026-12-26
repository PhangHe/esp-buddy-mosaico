# ESP Buddy for ESP-Mosaico

把 [WayAero/dsh-esp-buddy](https://github.com/WayAero/dsh-esp-buddy) 的 BLE 桌面伙伴移植到
ESP-Mosaico（ESP32-S31 + 480×480 CO5300 触摸屏）。设备通过 BLE NUS 连接电脑上的
DeepSeek Harness 插件，显示会话、Token、上下文占用和最近活动；有审批请求时显示完整
审批内容，并支持触摸 **允许一次 / 拒绝** 一键回复。

这是独立于原 ESP32-S3 固件的 Mosaico 实现：UI 用 ESP-GSP 重新设计，BLE 传输与 Buddy
协议直接复用上游 `esp_desktop_buddy` / `esp_desktop_buddy_transport_ble` 组件，因此
电脑端仍是原来的 Buddy 插件协议（protocol v2，NUS）。

## 仓库范围与固件下载

- 本仓库是 `esp-mosaico-vibe` 工作区里的 **`projects/buddy` 应用工程**；它使用工作区的
  Mosaico 工具、BSP/utils 子模块与固定 ESP-IDF 6.2。独立克隆后需放回
  `esp-mosaico-vibe/projects/buddy` 再 `idf.py -D IDF_TARGET=esp32s31 build`。
- 当前免编译固件是 GitHub Release **v1.4.0** 的附件：安装包
  `esp-buddy-mosaico-v1.4.0.irisfw`（构建/哈希见 `firmware/README.md`），另有
  `ota_0` `.bin`、`ui_apps.bin` 与 `SHA256SUMS.txt`。说明和校验值见
  [`firmware/README.md`](firmware/README.md)（仓库不提交编译产物；下载到 `firmware/`
  后在工作区根目录执行 `python mosaico.py iris system-update --bundle projects/buddy/firmware/esp-buddy-mosaico-v1.4.0.irisfw`；
  `--bundle` 不能与 `--project` 混用）。
- 发布仓库：<https://github.com/PhangHe/esp-buddy-mosaico>；固件 Release：
  <https://github.com/PhangHe/esp-buddy-mosaico/releases/tag/v1.4.0>。

> **当前进度**：**2026-12-26 晚 v1.4.0 已刷入并实机确认：纯色三页版 + IMU 自动旋转 + 顶栏电量 + 审批到达短震/三连音 + AI 键息屏/唤醒 + 顶部下拉设置（亮度/震动/提示音开关）**。
> 设备 `app_version=1.4.0`（`boot_id` 见下方固件构建节）。设置页可从三页顶边下拉打开、
> 上滑关闭；亮度 20–100 实时预览并保存；到达震动/提示音可分别关闭；设置写入 NVS。
> 电量/提示音细节见
> [电量与审批反馈文档](docs/feedback-and-battery.md)；AI 键细节见
> [AI 键息屏文档](docs/ai-key-sleep.md)；设置细节见
> [设置抽屉文档](docs/settings.md)；IMU 仍为 v1.1.1
> 的官方 presenter 路径（见 [IMU 自动旋转文档](docs/imu-auto-rotate.md)）。
> 真实 DSH 数据与纯色 UI 继续正常。
> [第二轮实机记录](docs/real-device-test-2026-12-26.md)保留 v1.0.0/纯色版历史记录；
> [实机测试记录](docs/real-device-test.md)、[代码复审记录](docs/code-review-2026-12-24.md)
> 为首轮旧 UI 资料。DSH Desktop profile 已安装并启用 `dsh-esp32-buddy` 0.6.0；
> Host **16/16**、IMU 纯逻辑 **36 checks** 通过。USB 掉线/松脱曾由数据线松动引起。

![实机：v1.4.0 状态页，真实 DSH 数据与 100% 电量](docs/screenshots/device-v140-status.png)

## 已实现

- **大字三页界面（2026-12-26 改版，纯色 `#0B0F17` 背景）**：状态 / 用量 / 连接三页，支持左右滑动和页脚
  `‹ 1 / 3 ›` 箭头翻页；状态页有 67px 中文状态（工作中 / 空闲 / 等待审批 / 已离线）、
  26px 左右的消息、会话计数与最近活动；用量页有 68px Token 大数字、上下文百分比和
  进度条；连接页显示已连接 / 设备名 / 配对 / 校时 / 传输 / 固件。
- **BLE 配对**：`DeepSeek-Mosaico` 外设名、MITM + LE Secure Connections 能力（未强制
  SC-only）、display-only 六位配对码；独立配对页用 81px 数字展示 `428 913`。
- **审批**：全屏审批页显示 40px 工具名、24px 自动换行/超长省略的中文提示和 76px 高
  的「允许一次 / 拒绝」按钮。触摸后通过 Buddy core 的 `approve_once` / `deny` 回传，
  本机显示 1.5 秒全屏结果页（绿色 ✓ / 红色 ✕），再等电脑清除或替换该审批。点击绑定
  当时显示的 prompt id；stale 状态不显示审批；入队失败或 core 拒收后重新显示审批供重试。
- **状态同步**：10 Hz 轮询 Buddy core/transport 快照；连接、配对、连接中、广播、离线
  各有等待/配对页；BLE 时间同步事件驱动时钟，未同步时显示 `--:--`。
- **顶栏电量（v1.2.0）**：BQ27220 每 10 s 读取；正常 `82%`，充电绿色 `充电 76%`，
  未充电且 ≤20% 红色 `低电 12%`，不可用 `--`。后台初始化/读取，失败只告警；不影响
  BLE/UI。Host 预览新增 `battery_low` / `battery_charging` / `battery_invalid` 三态
  （见 [`docs/feedback-and-battery.md`](docs/feedback-and-battery.md)）。
- **审批到达反馈（v1.2.0）**：新的 live 审批到达时，马达 GPIO8 两下短震（90 ms 两次，
  间隔 70 ms）+ ES8311 喇叭三连音（C6→E6→G6，440 ms，音量 65%，实时合成）。
  **翻页不震动；允许/拒绝不播放提示音；低电不发声**。同一 prompt id 不重复；
  stale/重开不触发；用户已实机确认。
- **AI 键息屏/唤醒（v1.3.0）**：短按 AI 键（GPIO7，40 ms 去抖）切换纯黑
  `sleep_layer`；息屏时隐藏 main/waiting/pairing/prompt/result 全部交互层并阻止触摸，
  再按恢复息屏前页面。息屏时 BLE/IMU/电量/审批提示继续运行；新的 live 审批到达会
  **自动亮屏**并显示审批页 + 短震/三连音。息屏画面见
  [`docs/screenshots/asleep.png`](docs/screenshots/asleep.png)。
  这是显示休眠，不是 MCU 深睡；无自动息屏超时/亮度调节/触摸唤醒。
- **顶部下拉设置（v1.4.0）**：在状态/用量/连接任意一页从屏幕最上沿向下滑，设置页
  从顶部滑出；向上滑收起并回到原页。含**显示亮度**（20–100，默认 80%）、
  **到达震动**开关、**提示音**开关（默认开）。亮度拖动时实时预览、松手保存；
  两个开关分别控制审批到达短震/三连音，翻页/允许/拒绝仍保持无触觉、无声音。
  设置自动保存到 NVS `buddy_settings`；打开设置时横向翻页被禁用、底层页面不可点；
  新审批到达自动关闭设置并显示审批页。截图见
  [`docs/screenshots/settings.png`](docs/screenshots/settings.png) /
  [`settings-changed.png`](docs/screenshots/settings-changed.png)。
- **Host 模拟器**：同一份 GSP 场景和控制器在 PC 上运行，使用确定性的演示数据，
  主界面带 `SIM` 徽标；不伪装成真实 DSH 数据。
- **中文渲染**：Source Han Sans SC 24px 常规子集（动态内容）+ 67/57/45/31/26px 粗体
  标题子集；GSP 字体用 `a8_rle` 压缩，以容纳大字与完整常用字覆盖。
- **IMU 自动旋转（v1.1.1，官方 presenter 路径）**：BMI270 50 Hz，直接读原始加速度；
  `|z|<0.80`、主轴 1.7×、稳定 300 ms 后按官方表选 0/90/180/270（y>0→0，x>0→90，
  y<0→180，x<0→270）；平放保持。旋转用
  `esp_gsp_esp_lcd_pause → esp_display_presenter_set_rotation → resume → flush`，
  画面与 GSP 触摸映射一起转；不碰 CO5300 MADCTL。36 项纯逻辑测试通过，用户实机确认
  **画面和触摸正常**（见 [`docs/imu-auto-rotate.md`](docs/imu-auto-rotate.md)）。

| 状态 · 工作中 | 用量 | 连接 |
|---|---|---|
| ![状态](docs/screenshots/dashboard.png) | ![用量](docs/screenshots/usage.png) | ![连接](docs/screenshots/connection.png) |
| **审批** | **审批（长提示自动省略）** | **已允许** |
| ![审批](docs/screenshots/approval.png) | ![长提示](docs/screenshots/approval_long.png) | ![已允许](docs/screenshots/allowed.png) |
| **配对码** | **等待连接** | **已拒绝** |
| ![配对](docs/screenshots/pairing.png) | ![等待连接](docs/screenshots/waiting.png) | ![已拒绝](docs/screenshots/denied.png) |
| **设置（默认 80%）** | **设置（20% / 两开关关）** | **上滑关闭回原页** |
| ![设置](docs/screenshots/settings.png) | ![设置改动](docs/screenshots/settings-changed.png) | ![设置关闭](docs/screenshots/settings-closed.png) |
| **设置打开时审批到达（自动收起）** | **实机 v1.4.0 休眠层** | |
| ![审批自动收起设置](docs/screenshots/settings-prompt.png) | ![实机休眠](docs/screenshots/device-v140-sleep.png) | |

上表截图来自 Host 模拟器（演示数据、带 `SIM` 徽标）：首轮实机截图仍保留在
[`docs/screenshots/device-*.png`](docs/screenshots/)；第二轮实机验证见
[`docs/real-device-test-2026-12-26.md`](docs/real-device-test-2026-12-26.md)。

## 模拟器预览（Host，演示数据）

在工作区根目录 `D:\esp-mosaico-vibe`：

```powershell
python mosaico.py project sim --project projects/buddy --interactive
```

想直接看审批页，先设置 `BUDDY_DEMO_STAGE` 再启动：

```powershell
$env:BUDDY_DEMO_STAGE = 'prompt'     # dashboard | prompt | prompt_long | stale_prompt | context_over | pairing | waiting
python mosaico.py project sim --project projects/buddy --interactive
```

Host 时间线（`components/app_buddy/host/platform_pc.c`）：连接后 2.5 秒出现第一条审批 →
作出选择后先等 1.2 秒模拟电脑处理 → 3 秒后下一条审批（四条中英文样例循环）→ 42 秒时
模拟断线 2 秒广播 → 3 秒配对码 → 0.8 秒连接中 → 重新连接。未作答的审批
会停留到模拟断线，不会自动放行。主界面用页脚箭头 / 左右滑动翻到用量、连接页。
Host 模拟器不初始化 BLE，也不访问设备或 DSH。

也可以无界面运行：

```powershell
python tests\run_sim_scenarios.py                    # 10 个场景，约 35 秒
python tests\run_sim_scenarios.py --only dashboard,prompt_allow
```

详见 [`tests/README.md`](tests/README.md)；场景文件在 [`tests/sim/`](tests/sim/)，报告和
截图写入 `build-sim/reports/<name>/`。

## 验证记录

### 实机验证：首轮通过（2026-12-24）

用户明确同意后，在 ESP-Mosaico（ESP32-S31）上完成：

- `python mosaico.py iris system-update --project projects/buddy` 成功安装
  `buddy-system-update.irisfw`（1,672,164 字节），`ota_0.bin` 2,050,720 字节、
  `ui_apps.bin` 715,024 字节；系统报告 firmware/system partitions healthy。
- Windows 配对 `DeepSeek-Mosaico`（display-only 六位码，用户确认）；日志出现
  `encrypted=1 bonded=1`、MTU 256、`tx subscribe notify=1`。重启后按绑定自动重连，
  无需重新配对。
- 真实 DSH 数据在设备上实时更新（无 `SIM`）：例如 09:11 为 SESSIONS 3 / RUNNING 1 /
  TOKENS 417M / CONTEXT 43% · 451K / 1.05M；09:38 为 4 / 1 / 469M / 57% ·
  600K / 1.05M。时钟随本地时间同步，新测试会话出现在 SESSION ACTIVITY。
- 真实审批：用 DSH 临时会话（访问模式“仅可查看”）触发 `pwsh` 写文件请求，设备显示
  中文审批页。用户触摸 **Allow Once** → 测试文件创建、DSH 继续；用户触摸 **Deny** →
  文件未创建，DSH 会话回复“未完成：写入权限请求被拒绝。”，设备日志
  `buddy_ble: permission deny for prompt p_87e4…`。

![实机实时 DSH 数据](docs/screenshots/device-dashboard.png)
![设备上的真实审批页](docs/screenshots/device-approval.png)

完整步骤、文件证据和下述待排查问题见 [`docs/real-device-test.md`](docs/real-device-test.md)。

**首轮发现，仍待排查：**

- 审批提示出现/操作后，Iris USB 的 `screenshot` / `device-status` 多次超时
  （`504 device_timeout`、`Iris 0.2 not ready`、`ownership is retained`）；
  等待/重启 Iris Gateway 会话或物理重启后恢复，恢复后 BLE 自动重连，不影响审批回传。
  根因未确认，需要排查 Iris Gateway/USB 与固件任务负载。
- `task_stack_free_min_bytes` 约 1,592–1,752 B；`free_internal` 约 131–135 KiB，
  `crash_count=0`。该字段**只测 Iris worker 栈**（栈 3,328 B；空闲约一半），不是系统
  最小栈或 GSP/Buddy/NimBLE 余量，已订正；这些任务的高水位仍待测（`iris memory` 两次
  失败）。另见启动日志的 `present_te` TE 调度警告与
  `gpio_install_isr_service already installed`。

### 代码复审与修复（2026-12-24）

独立复审（UI 状态机 + BLE 运行时）与逐行检查后修复了：点击绑定错 prompt、stale prompt
仍可点、回覆入队失败/core 拒收无重试、prompt 字段读取撕裂、context 超窗口数值被截断、
Host passkey 溢出与断线 prompt 重放、清理路径 UAF、Kconfig 最大长度与缓存不一致、
entry 全空时不显示占位等。完整问题表、未改项（如整包快照原子性、render-task 上的
轮询架构）和验证记录见 [`docs/code-review-2026-12-24.md`](docs/code-review-2026-12-24.md)。

### Host 模拟器：通过（16 场景）

`python tests/run_sim_scenarios.py`（大字三页版：1,938 字符集、24 px 动态中文 + 粗体标题）：

| 场景 | 验证点 | 结果 |
|---|---|---|
| `dashboard` | 状态页 `工作中`、67px 状态 / SIM / 最近活动 / 无遮罩 | PASS |
| `pages` | 箭头跳到用量页、横向滑动到连接页、首末页箭头禁用、页面层显隐 | PASS |
| `prompt_allow` | 全屏审批、允许一次回调、隐藏主层、绿色结果环、自动回到主界面 | PASS |
| `prompt_deny` | 拒绝回调、红色结果环与已拒绝、自动回到主界面 | PASS |
| `prompt_long` | 长中文提示在五字行内自动省略、不遮挡按钮 | PASS |
| `stale_prompt` | `live=false` 的审批隐藏、`已离线` 状态页、无审批交互 | PASS |
| `context_over` | 翻到用量页后显示 `125% · 250K / 200K`，进度条封顶（人工检查截图） | PASS |
| `battery_low` / `battery_charging` / `battery_invalid` | 顶栏 `低电 12%` / `充电 76%` / `--` 三态互斥 | PASS |
| `asleep` | AI 键息屏层可见、交互层隐藏，息屏时顶部下拉不能打开设置 | PASS |
| `settings` | 顶边下拉打开设置；横向滑动/点底层无动作；亮度到 20%（提交 arg=20）；两开关关闭；上滑关闭后仍在原页 | PASS |
| `settings_prompt` | 设置打开时新审批到达，Drawer 自动关闭并显示审批页 | PASS |
| `pairing` | 配对页、81px 六位配对码、主层隐藏 | PASS |
| `waiting` | 等待连接页、`正在广播` pill、主层隐藏 | PASS |
| `auto_cycle` | 自动首条审批 → 允许 → 下一条 → 拒绝 → 第三条长中文审批 | PASS |

另检查了：Host 源码在 `gcc -std=c11 -Wall -Wextra -Werror -fsyntax-only` 下无警告；
`gspc diagnose` 为 0 条诊断；`gspc build --font-codec a8_rle` 成功。场景断言只验证可见性
和回调；布局/中文显示由上述截图人工检查。Host 审批只验证 UI 与
演示状态机，**不能证明** NimBLE 配对、真实 BLE 传输或触屏硬件。

### 固件构建与安装

**通过；当前设备运行 v1.4.0（纯色背景大字三页 + IMU 自动旋转 + 顶栏电量 +
审批到达短震/三连音 + AI 键息屏/唤醒 + 顶部下拉设置），`app_version=1.4.0`、
`boot_id=16000846468503903158`。**
在已激活的固定 ESP-IDF（6.2.0，commit `7b9cc1ac…`）中：

- **v1.4.0（当前安装）**：GSP 原生 top-edge `settings_drawer`（对象 118 → **140**）：
  显示亮度滑块 20–100（默认 80%）、到达震动/提示音开关；新组件 `app_settings`
  （NVS `buddy_settings`，不改 `vibe_prefs`/`sysmeta`）；`app_display` 增加亮度 inbox +
  `app_display_set_brightness`（main 串行 GSP pause → CO5300 0x51 → resume/flush）；
  `app_feedback` 在到达 cue 读取开关；`main` 每 20 ms 同时轮询亮度与方向；打开设置时
  禁底层 PageFlow，新审批自动收起设置，息屏时不能从顶部拉出设置。
  `project(buddy VERSION 1.4.0)`、`CONFIG_APP_PROJECT_VER="1.4.0"`、连接页标签
  `Buddy 1.4.0`。`idf.py` → `BUDDY_BUILD_EXIT=0`；`gspc diagnose` 0 条诊断；
  GSPB **884,048 字节**，`ui_apps.bin` **884,112 字节**（1 MiB 余 164,464 字节 / 15.7%）；
  `iris system-update --skip-build` → `succeeded 100.0%` / `healthy`。
  Host **16/16** + IMU 逻辑 **36 checks** 通过。
- **当前实机确认**：`app_version=1.4.0`、`firmware_mode=normal`、`reset_reason=3`；
  `boot_id=16000846468503903158`。用户亲手确认全部正常（确认时构建
  `boot_id=12104239937020663336`，2026-12-26 晚）：三页顶边下拉/上滑关闭回原页；
  亮度实时变化、非 80 值重启保留；到达震动/提示音分别只影响对应反馈且重启保留；
  设置打开时新审批到达自动收起并显示审批页。日志捕到 Drawer 手势
  （`drawer gesture ... open=0→1`、`open=1→0`）和 `gsp_board: display brightness set to 80%`。
  astyle 只重排两行续行缩进后重建复刷为 `1600…`；启动日志显示
  `gsp_board: display brightness set to 53%`，即用户测试保存的亮度经 NVS 跨刷机保留。
  AI 键息屏/唤醒、BQ27220/马达/ES8311、IMU 官方 presenter 路径保持正常。

| 当前 `build/`（v1.4.0，已安装） | 大小 | SHA-256 |
|---|---|---|
| `build/buddy.bin` | 2,264,480 字节 | `0620F14B…89EC8A10` |
| `build/buddy.elf` | 19,965,264 字节 | `5F1661EA…C76A64` |
| `build/buddy.map` | 11,051,419 字节 | `659A952E…38A865FF` |
| `build/ui_apps.bin` | 884,112 字节 | `B8B7CCDC…1612B768` |
| `build/buddy-system-update.irisfw` | 2,013,300 字节 | `A6A43053…F7870B28` |

- 构建日志唯一警告仍是 ESP-IDF 对保留 `vibe_mode` 分区的尺寸提示（1.75 MB 装不下
  ~1.96 MB 的 `buddy.bin`）；该分区不是安装目标（`main_app` 13.2 MB，`buddy.bin` 写入
  0x210000）。没有修改 `partitions.csv`。
- `python -m pre_commit run --all-files` 通过（含 astyle、ruff、许可证/大文件/构建产物
  检查）。
- 历史：2026-12-24 首轮装的是旧 UI（`ui_apps.bin` 715,024 B；`buddy.bin` 2,050,720 B）；
  17:53 刷入渐变背景大字三页版（`boot_id=15707452144745799988`）；18:22 刷入纯色版
  v1.0.0（`ui_apps.bin` 864,336 B，`ota_0.bin` SHA `8db3e18e…f750d5`，`boot_id`
  `6402614643915346717`），已发布为 GitHub Release v1.0.0；随后实验了 v1.1.0（BSP
  MADCTL 旋转路径，方向不对），最终以 v1.1.1 的官方 presenter 路径替换并确认。
  v1.2.0 加 BQ27220 电量、审批到达短震/三连提示音；v1.3.0 加 AI 键息屏/唤醒与
  审批到达自动亮屏；v1.4.0 加顶部下拉设置（亮度/到达震动/提示音，自动保存）；
  首轮细节见
  [`docs/real-device-test.md`](docs/real-device-test.md)，第二轮刷机与首屏验证见
  [`docs/real-device-test-2026-12-26.md`](docs/real-device-test-2026-12-26.md)。

### 硬件使用情况（v1.4.0）

设备日志确认主板为 **v1.2**。对照官方 ESP-Mosaico V1.2 用户指南与 BSP：

- **已用**：CO5300 480×480 屏 + CST9220 触摸 + TE；ESP32-S31 双核 320 MHz /
  BLE LE（NimBLE）/ 16 MB PSRAM / 16 MB NOR（固件、NVS、coredump）；
  BMI270 加速度 50 Hz（自动旋转）；BQ27220 电量计（v1.2.0 顶栏）；
  振动马达（仅审批到达）；ES8311 + NS4150B + 喇叭（仅审批到达三连音）；
  AI 功能键（v1.3.0 短按息屏/唤醒）；TinyUSB CDC（Iris 日志/截图/system-update）；
  显示亮度调节（v1.4.0，CO5300 0x51）；电源/充电基础链路。
- **部分使用**：BQ27220 只读 SOC 与电流符号（未做 65 mAh 专属校准、未显示
  电压/温度）；ES8311 只用了扬声器（麦克风未用）；BMI270 只读加速度（陀螺仪、
  共用 INT 未用）；马达/喇叭只用于审批到达（用户明确不要翻页震动与允许/拒绝提示音）；
  USB 仅为设备 CDC（OTG Host/HID/UAC/MSC 与 HUSB320 角色/对外供电未用）；
  AI 键只做短按息屏切换，无长按/双击/翻页/确认等其它动作；息屏是纯黑层，不是面板
  Display Off/MCU 深睡；亮度只可手动调，无自动息屏超时/自动亮度。
- **未用**：双 BMM150 磁力计（0x11/0x12）、
  128 MB SPI NAND、Wi‑Fi 6 / 802.15.4（Thread/Zigbee）/蓝牙 Classic、USB OTG
  Host、左右扩展槽与模块 EEPROM/3.3 V·5 V 对外供电、可选的摄像头/摇杆/交互/
  ToF/热成像/继电器/矩阵 LED 模块、自动息屏超时/深睡、`bsp_power_*`
  深度睡眠/关机控制。BOOT 键仅启动；POWER 键由 SAM8108 硬件处理。v1.2 没有可编程
  状态 LED（v1.0 的 GPIO3 已取消），也不再有 Codec
  独立电源域（GPIO56）。

更详细的未用硬件与后续优先级见 [`docs/hardware-audit-v1.2.md`](docs/hardware-audit-v1.2.md)。

### 尚未验证

- 长时间连续运行、反复断线/重连、重启与低电量的稳定性；**电量计按 80 mAh
  的 BSP 临时 CEDV profile 估算 65 mAh 电芯**，SOC 精度需按本机电池校准后确认。
- AI 键手动息屏、亮度/震动/提示音设置已做；仍无自动息屏超时、自动亮度、触摸唤醒、
  MCU 深睡/关机；麦克风、
  磁力计、NAND、Wi-Fi/Thread、USB Host 与扩展槽仍未接入（见“硬件使用情况”）。
- **IMU 自动旋转**：用户已确认官方正立下画面与触摸正常，启动日志覆盖 0/90/270°；
  **180° 档、平放保持、四向手势翻页**尚未逐一实机目视走完（纯逻辑测试覆盖）；
  官方 UI 的“触摸期间禁止旋转”门控尚未接入 GSP。
- **新 UI 的实机复测覆盖等待页、用量页（渐变版）、连接页（纯色版）与状态页（v1.3.0）**：
  Allow Once / Deny 的触摸回传、长提示省略、配对码页的真实截图尚未重跑
（Host 16/16 场景与旧版实机已验证过逻辑）。
- Iris USB 在审批流程中的间歇超时根因；GSP render / Buddy core / NimBLE host 的任务栈
  高水位（`task_stack_free_min_bytes` 只测 Iris worker，不是系统最小栈）；TE 调度警告。
- 角色包/Folder Push、设置持久化等未移植功能（见下）。

### `ui_apps` 分区预算（大字三页版）

Mosaico 保留布局中 `ui_apps` 只有 1 MiB（0x100000 = 1,048,576 字节）。新 UI 用
**24 px 常规中文 + 67/57/45/31/26 px 粗体标题**替代旧版 16 px 单字号；默认 A8 字体
会让 bundle 达到约 1.5 MiB，因此本轮在项目内增加
[`cmake/buddy_ui_bundle.cmake`](cmake/buddy_ui_bundle.cmake)（Mosaico wrapper 没有透传
`FONT_CODEC`），给 GSP 编译加 `FONT_CODEC a8_rle`。字节预算：

- 动态中文：Source Han Sans SC **24 px Regular**，`charset_buddy.txt` 仍覆盖
  **1,938 个字符 / 1,803 个汉字**（ASCII、常用标点、频率最高的 1,800 字，以及 Host 演示、
  UI 文案和 controller fallback 用到的全部汉字）。RLE 后该字体约 **688 KB**；
- 大号中文：Source Han Sans SC **Bold** 子集，按 67/57/45/31/26 px 现烤；GSPC 只为每个
  字号实际引用的字符生成 GFB，所以粗体标题合计 **49,040 字节（约 48 KB）**；
- 小号标签：16 px Regular（只含界面小字）与 DejaVu Sans（数字/英文），加图标资源；
- 背景按用户要求改为纯色 `#0B0F17`（移除旧的 `bg` 渐变与 `orb_top`/`orb_bottom` 两个
  装饰圆），不再有背景图资源。
- 当前（v1.4.0 纯色版 + 电量顶栏 + 息屏层 + 设置抽屉）GSPB **884,048 字节（863.3 KiB）**；`ui_apps.bin` **884,112 字节**；
  距 1 MiB 上限余 **164,464 字节（160.6 KiB，15.7%）**。日志中的
  `Resource usage estimate` 为 `Bundle flash 863.3 KiB / 884,048 bytes`。未修改
  `partitions.csv`。
- `a8_rle` 不是 Mosaico 默认封装路径：若未来升级 GSPC/ESP-GSP 或修改 wrapper，确认
  `FONT_CODEC a8_rle` 仍被支持；回退到 `a8` 需要把 24 px 动态子集缩到约几百字，会明显
  降低生僻字覆盖。完整 1,938 字 24 px 子集在 a8 下实测约 1.12 MB，单字体就超出余量。

更偏门的汉字（不在 1,803 常用字和 UI 文案内）仍可能显示缺字；后续可评估外置动态字体
（`font_link`）或扩大字符集，而不必破坏三页大字的布局。旧版的 16 px 单字体方案与
`ui_apps.bin` 715,024 B 记录保留在首轮实机文档中。

## 架构

```
main/main.c                    组合根：NVS → Recovery → GSP/显示 → app_buddy → app_feedback/按需 BLE
components/app_buddy/          可移植 GSP UI 控制器 + 生成场景 + Host 后端（不含 BLE）
  include/app_buddy.h          状态快照、动作、公开 API
  app_buddy.c                  UI 差量更新、审批/确认状态机
  ui/main.json                 由 tools/buddy_ui_generate.py 生成
  ui/fonts/                    DejaVu + Source Han Regular/Bold 子集 + 字符集
  host/platform_pc.c           确定性演示数据、Host 生命周期、BUDDY_DEMO_STAGE
components/app_buddy_ble/      设备专用：Buddy core + NimBLE NUS + 时间同步 + 审批回传
components/app_display/        BSP 面板/触摸 → GSP 显示配置（沿用模板）
components/app_orientation/    v1.1.1：BMI270 官方四向规则 + presenter rotation 串行任务
components/app_feedback/       v1.2.0：BQ27220 电量任务 + 马达/ES8311 审批到达提示
components/app_controls/       v1.3.0：AI 键 20 ms 轮询/40 ms 去抖 → 息屏/唤醒切换
components/app_settings/       v1.4.0：NVS `buddy_settings`（亮度/震动/提示音）
cmake/buddy_ui_bundle.cmake    本地 UI bundle 包装（FONT_CODEC a8_rle + Mosaico 打包契约）
third_party/esp_desktop_buddy* 上游 Buddy 协议组件（原样复制，MIT）
main/                          启动顺序与失败降级
tests/sim/*.json, tests/run_sim_scenarios.py   场景与运行器
tests/run_orientation_logic.py, tests/orientation_logic_test.c  IMU 纯逻辑回归（36 checks）
tools/buddy_ui_generate.py     场景生成器（改 UI 请改这里）
tools/build_font_charset.py    字符集与常规字体子集生成
tools/build_bold_font.py       粗体标题字体子集生成
docs/design/                   大字三页版设计稿（HTML 源 + 预览 PNG）
docs/screenshots/              模拟器与实机验证截图
```

数据流：

```
DSH 插件 ──BLE NUS/Buddy v2──▶ esp_desktop_buddy_transport_ble
                                     │
                              esp_desktop_buddy（快照/审批/时间同步事件）
                                     │ app_buddy_ble（100 ms 轮询）
                                     ▼
                     app_buddy_state_t ──app_buddy_apply──▶ GSP 场景
触摸 Allow/Deny ──app_buddy_take_action──▶ app_buddy_ble ──▶ core.approve_once/deny ──▶ DSH

BMI270 (I2C0 0x69) ──app_orientation 50 Hz──▶ 目标角度 ──main──▶ app_display_rotate()
  (GSP pause → esp_display_presenter_set_rotation → resume → flush)

BQ27220 (I2C0 0x55) ──app_feedback 10 s──▶ app_buddy_state_t 电量 ──▶ 顶栏三态标签
新审批 id ──app_buddy_ble──▶ app_feedback_approval_arrived() ──▶ 马达 2 脉冲 + 三连音
AI 键 GPIO7 ──app_controls 20 ms──▶ app_buddy_set_screen_asleep() ──▶ sleep_layer
新审批 id（息屏时）──app_buddy_ble──▶ 自动亮屏 ──▶ 显示审批页 + 提示音/短震
设置 Drawer 下拉/上滑 ──gsp 事件──▶ app_buddy ──listener──▶ app_settings/main
  brightness_preview/commit ──▶ main 串行 pause → CO5300 亮度 → resume/flush
```

各组件契约、线程/生命周期、字段单位与失败语义写在：
[`app_buddy/README.md`](components/app_buddy/README.md)、
[`app_buddy_ble/README.md`](components/app_buddy_ble/README.md)、
[`main/README.md`](main/README.md)。`AGENTS.md` 记录本项目后续开发约定。

## 真实设备安装与联调（2026-12-24 首轮；2026-12-26 大字三页版，晚 v1.4.0 设置抽屉）

1. **编译**。激活工作区固定 ESP-IDF（当前环境为
   `D:\esp\esp-idf`，`D:\esp\activate-idf.ps1`）后，在 `projects/buddy`：
   ```powershell
   idf.py -D IDF_TARGET=esp32s31 build
   ```
2. **安装（已执行多轮构建，设备当前为 v1.4.0）**。
   - 2026-12-24 首轮：`mosaico.py iris system-update --project projects/buddy` 从 Vibe
     Mode Recovery 写入旧 UI 的 `buddy` 1.0.0；记录见
     [`docs/real-device-test.md`](docs/real-device-test.md)。
   - 2026-12-26 17:53：按用户要求把大字三页版（渐变背景）重新 `system-update`；
     `succeeded 100.0%`、分区健康，`boot_id=15707452144745799988`。
   - 2026-12-26 18:22：按“背景改成纯色”的要求刷入纯色版；`succeeded 100.0%`、分区
     健康，`boot_id=6402614643915346717`。18:22 起设备连接页显示 `已连接 / 已绑定 /
     已同步` 与实时 DSH 数据（453M → 462M tokens、67% → 68% 上下文）。
   - 2026-12-26 晚：IMU 自动旋转 v1.1.1 最终通过官方 **presenter rotation** 实现并
     实机确认：先尝试 BSP MADCTL 层（方向/效果不对），再试 +90° 偏移仍不对；最后按
     官方 Vibe Mode 源码改为 `esp_display_presenter_set_rotation` + 官方原始轴映射
     （无偏移），刷入后 `app_version=1.1.1`、`boot_id=17890924548277905316`；
     用户在官方正立（raw y≈0.95）确认**画面与触摸都正常**。细节、
     日志与踩坑记录见 [`docs/imu-auto-rotate.md`](docs/imu-auto-rotate.md)。
   - 2026-12-26 晚：v1.2.0 加入 BQ27220 顶栏电量与审批到达反馈（两下短震 +
     三连提示音；翻页不震、允许/拒绝不响）。刷入后 `app_version=1.2.0`、
     `boot_id=8088398229474131273`；顶栏显示 `100%`，BQ27220/马达/ES8311 初始化
     日志正常；用户确认审批到达提示音+震动可用、其余操作无额外反馈。详见
     [`docs/feedback-and-battery.md`](docs/feedback-and-battery.md)。
   - 2026-12-26 更晚：v1.3.0 加入 AI 键息屏/唤醒、息屏触摸屏蔽、审批到达自动亮屏；
     刷入后 `app_version=1.3.0`、`boot_id=17551654675912553480`；日志
     `AI key ready` / `AI key: screen sleep` / `wake screen` 正常；用户确认三项均正常。
     详见 [`docs/ai-key-sleep.md`](docs/ai-key-sleep.md)。
   - 2026-12-26 更晚：v1.4.0 加入顶部下拉设置（亮度、到达震动/提示音开关，自动保存），
     刷入后 `app_version=1.4.0`；详见 [`docs/settings.md`](docs/settings.md)。
   - 安装前后若旧 Gateway 遗留 orphaned ownership，可先 `iris reconcile --device-id
     <id>` 再 `iris claim --device-id <id>`。用户确认此前 USB/串口掉线是数据线问题；
     换线后刷机、截图与 COM6/COM7 均恢复稳定（是否长期无偶发仍需观察）。
     日志、哈希、实机截图与已知问题见
     [`docs/real-device-test-2026-12-26.md`](docs/real-device-test-2026-12-26.md)。
3. **电脑端插件**。设备广播名 `DeepSeek-Mosaico`。当前 DSH 为 `0.3.0-rc.4`：
   - 上游 `WayAero/dsh-esp-buddy` v0.5.1 声明适配 DSH `0.2.0-rc.2`；
   - fork `elrondliu/dsh-esp32-buddy` v0.6.0 声明适配 DSH `^0.3.0-rc.2`，静态核对与
     本固件使用相同的 protocol v2（`BUDDY_STATE_PROTOCOL_VERSION = 2`）、快照字段和
     审批回复格式；
   - **已安装并启用** fork `dsh-esp32-buddy` v0.6.0（通过 DSH 插件管理器安装，profile
     `desktop` 以 `link:D:/dsh-esp32-buddy` 引用本地源码）。Windows 蓝牙中已配对
     `DeepSeek-Mosaico`；插件自动连接并接收实时数据/审批。当前会话的权限预设未被
     修改。若不再需要，在 DSH「插件 → ESP Buddy」中停用或卸载即可。

设备端细节：NVS 只由 `main` 初始化，不擦除/不格式化；NVS 失败或 BLE 启动失败时显示
离线说明页，Recovery 与 UI 继续运行。BLE 配对使用 display-only 六位码，电脑侧确认后
才加密订阅；审批回覆的立即入队错误和 core `ERROR_ACTION` 会记录并按需重新显示审批，
但协议没有传输层 ACK，实际是否送达仍以 Host 后续状态为准。

## 已知限制 / 未移植

- 不是原 ESP32-S3 固件的完整功能移植：未实现角色包/Folder Push、GIF/情感动画、
  多场景导航、活动日志、自动休眠/自动亮度、Wi-Fi 同步等；设置页只有亮度、
  到达震动、提示音三项。
- **IMU 自动旋转（v1.1.1）**：仅四个 90° 档位；`|z|≥0.80` 的平放/斜放保持上一方向
  （官方规则，不跟踪平放旋转）；无 gyro/磁力计支持；没有设置开关；未接入“触摸时
  禁止旋转”门控；Iris 截图不能判断物理方向。180° 与平放保持未单独目视验证。
- **电量与审批反馈（v1.2.0）**：BQ27220 的 BSP 临时 CEDV profile 按 80 mAh 电芯
  标定，本机是 65 mAh，SOC 为估算；只在未充电且 ≤20% 显示低电，不发声音；无
  亮度/息屏/音量/震动强度设置；马达与喇叭只用于审批到达（用户明确不要翻页震动和
  允许/拒绝提示音）。提示音日志行因设备日志缓冲缺口未保留，以用户实机确认为准。
- **AI 键息屏（v1.3.0）**：短按切换息屏/唤醒；息屏是纯黑 sleep 层（隐藏全部交互层
  并屏蔽触摸），不是 MCU 深睡或面板 Display Off；BLE/IMU/电量/提示音继续运行，
  无亮度调节、自动息屏超时、触摸唤醒或长按/双击动作。审批到达会自动亮屏；同一
  prompt 重开/stale 不亮屏。新审批到达自动亮屏已由用户确认。
- **设置抽屉（v1.4.0）**：亮度 20–100、到达震动/提示音开关，存 NVS `buddy_settings`；
  无自动息屏超时/自动亮度/音量/震动强度；两开关只影响审批到达；翻页/允许/拒绝始终
  无触觉/声音。亮度预览经 GSP pause/resume，拖动时可能有一次全屏重绘；松手值必应用。
- 静态标签为中文（品牌名、Token、字号单位等保留拉丁）；会话消息、活动条目、审批提示
  按电脑发来的 UTF-8 内容显示。中文覆盖限于上述 1,938 字字符集（1,803 汉字），生僻字/
  emoji 可能缺字；审批内超长文本最多 5 行并自动省略，无法滚动。
- Buddy 命令处理器（name/owner/unpair/status）留空，当前插件实时状态/审批不需要它们；
  其余命令会得到 core 的 unsupported 应答。
- 只使用 Buddy protocol v2；更老的协议版本不支持。
- 审批回覆无传输层 ACK：入队失败或 core 明确拒收会重新显示审批供重试；已入队但传输中
  丢失、或 Host 未清除/替换时无法确认送达；本机 1.5 秒确认只代表已尝试回传。
- `context_value` 超过窗口时仍显示真实 used 和 >100% 文本，进度条封顶 100；这是有意
  行为（见 `context_over` 场景），不会把 used 静默截成窗口大小。
- Host 模拟器数据全部是演示数据；启动时若没有收到状态/时间，设备显示等待/已连接页和
  `--:--`，不会默认展示伪造数据。
- 首轮实机验证了显示、触摸、BLE 配对/重连、实时 DSH 数据和旧版审批；第二轮验证了三页
  新版 UI 的启动、真实 DSH 用量页和 `a8_rle` 字体渲染；纯色版验证了连接页与持续数据
  刷新；v1.1.1 实机确认了 BMI270 原始轴识别、presenter 旋转与画面/触摸同步，并验证
  0/90/270° 切换；v1.2.0 实机确认了 BQ27220 电量读取、顶栏 `100%`、马达/ES8311
  初始化与审批到达短震+三连音；v1.3.0 实机确认 AI 键息屏/唤醒、息屏触摸屏蔽与
  审批到达自动亮屏；v1.4.0 实机确认设置抽屉、亮度/开关与持久化。**新版审批/配对码页的实机触摸回传、纯色版
  用量页实拍尚未重跑**。
  此前 USB/Iris 掉线疑与数据线有关（换线后恢复）；长时间稳定性、独立任务栈高水位与
  TE 调度问题仍待排查，详见两轮实机文档。

## 资源、许可与致谢

- 协议核心/BLE 传输来自 [WayAero/esp32s3-buddy](https://github.com/WayAero/esp32s3-buddy)
  commit `47bf6b9e…`，原样复制在 `third_party/`（MIT，未改一行）。
- 视觉与协议设计来自 [WayAero/dsh-esp-buddy](https://github.com/WayAero/dsh-esp-buddy)；
  插件图标复用其 MIT 素材（许可证在 `components/app_buddy/ui/images/`）。
- 大字三页版参考了 Mosaico IDEA 200406 的 [DSH 状态桌面机](https://mosaico.ai/zh-hans/software/a8sCjNbUfC7L)
  （MIT）的三页结构与底部翻页；未复用其代码/图片，仅借鉴布局思路。
- DejaVu Sans（Bitstream Vera/DejaVu 许可）与 Source Han Sans SC（SIL OFL 1.1，Regular
  与 Bold）许可证随字体保留；子集命名为 `SourceHanSansSC-Buddy.otf` 与
  `SourceHanSansSC-Buddy-Bold.otf`。
- 完整来源与许可表见 [`ATTRIBUTION.md`](ATTRIBUTION.md)、
  [`third_party/README.md`](third_party/README.md)。
- ESP-GSP、ESP-IDF、ESP-Mosaico BSP/utils 来自当前工作区的托管依赖/子模块，未修改。
