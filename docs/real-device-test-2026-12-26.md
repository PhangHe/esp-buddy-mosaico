# 第二轮实机：大字三页版刷机与首屏验证（2026-12-26）

用户确认「大字三页版」方向后要求“帮我烧录进去吧”。本轮把重设计后的 GSP 场景、
controller、字体与 `a8_rle` 构建适配一起刷入同一台 ESP-Mosaico 设备。设计来源、最初
概念稿和取舍见 [`design/README.md`](design/README.md)；首轮（旧 UI）记录见
[`real-device-test.md`](real-device-test.md)。

> **后续状态（18:22）**：用户随后要求“背景改成纯色”。换掉有问题的数据线后 USB/COM
> 恢复，纯色版已通过 `iris system-update` 刷入：GSPB 863,696 B、`ui_apps.bin` 863,760 B、
> `buddy.bin` SHA-256 `F348E5A4…03E85DF`、新 `boot_id=6402614643915346717`；实机连接页
> 18:22 起显示纯色背景、`已连接 / 已绑定 / 已同步` 及 453M → 462M tokens 的真实数据
> （见 `screenshots/device-solid-connection.png` / `device-solid-final.png`）。
> 下文“17:53”章节的截图、渐变背景哈希与 BLE 首屏结果仍属于**第一版大字三页版**；
> 纯色版是它的后续替换构建。

> **v1.1.1（晚间）**：按官方 Vibe Mode 源码重做 BMI270 自动旋转（presenter
> rotation，官方原始轴映射），用户实机确认**画面与触摸都正常**。当时
> `app_version=1.1.1`、`boot_id=17890924548277905316`；
> 细节、踩坑过程与官方来源见 [`imu-auto-rotate.md`](imu-auto-rotate.md)。
>
> **v1.2.0**：加 BQ27220 顶栏电量 + 审批到达短震/三连音。当时
> `app_version=1.2.0`、`boot_id=8088398229474131273`（用户确认时
> `4327544420366026791`；astyle 格式化后重建复刷），顶栏显示 `100%`；用户确认
> 到达反馈正常，翻页/允许/拒绝无额外反馈。见 [`feedback-and-battery.md`](feedback-and-battery.md)。
>
> **v1.3.0**：加 AI 键息屏/唤醒、息屏触摸屏蔽与审批到达自动亮屏。
> 当时设备 `app_version=1.3.0`、`boot_id=17551654675912553480`（用户确认时
> `6232313881005826334`；仅 astyle 格式化重建复刷）；用户确认三项均正常。
> 见 [`ai-key-sleep.md`](ai-key-sleep.md)。
>
> **v1.4.0（当前）**：加顶部下拉设置（亮度 20–100、到达震动/提示音开关，自动保存）。
> 当前设备 `app_version=1.4.0`、`boot_id=16000846468503903158`（用户确认时
> `12104239937020663336`；astyle 仅重排两行续行后重建复刷）；用户亲手确认全部
> 正常。见 [`settings.md`](settings.md) 与文末 v1.4.0 节。

## 构建与安装

- 固定 ESP-IDF 6.2.0 / commit `7b9cc1ac…`：
  `idf.py -D IDF_TARGET=esp32s31 build` → `BUDDY_BUILD_EXIT=0`，唯一警告仍是保留的
  `vibe_mode` 分区容量提示。
- GSPC 0.13.0 + `FONT_CODEC a8_rle`（项目内
  [`cmake/buddy_ui_bundle.cmake`](../cmake/buddy_ui_bundle.cmake)）：
  `Bundle flash 844.0 KiB / 864,272 bytes`；24px 动态中文字体 688,187 B、Bold 标题
  合计 49,040 B。`gspc diagnose main.json` 为 0 条诊断；Host 10/10 场景通过。
- 刷机前 Iris 旧 Gateway 成为 orphaned owner（49944）；用
  `mosaico.py iris reconcile --device-id 4553502d4952495301001c2904d44700 --project projects/buddy`
  清理死所有权，再 `iris claim` 到当前 Gateway（55737）。这是 Iris 工具链状态，不是
  固件问题。
- `python mosaico.py iris system-update --project projects/buddy`（日志
  `D:\esp\buddy-system-update-redesign.log`）：
  - `system update: succeeded 100.0%`
  - `validation: target firmware and system partitions are healthy`
  - `ota_0.bin` → 2,052,400 字节，SHA-256 `8db3e18e…f750d5`
  - `ui_apps.bin` → 864,336 字节，SHA-256 `fb76a67b…73d4ba`
  - `partition-table.bin` → 4,096 字节（未变）
  - `buddy-system-update.irisfw` → 1,893,046 字节，SHA-256 `5987698f…95de7`
  - 新 `boot_id=15707452144745799988`（刷机前为 `11845724563533855088`）。

![刷机后首帧：大字等待连接页](screenshots/device-redesign-waiting.png)

## 启动、BLE 与真实数据

- **新 UI 正常启动**：刷机重启后的第一张 Iris 截图（`device-redesign-waiting.png`）就是
  新版「等待连接」页：45px 粗体标题、24px 两行引导、圆角图标与 `正在广播` pill；
  说明 `a8_rle` 字体在设备上能正确解码与渲染，未出现方框/缺字。
- **BLE 重连经历了一次重新配对周期**：日志中依次出现
  `deleted old bond for repeat pairing` → `pairing code available on device display` →
  `encryption change status=0 encrypted=1 bonded=1` → `tx subscribe notify=1`。第一次
  （uptime 59.3s）连接后断开 `reason=531`；第二次（64.7s）加密后也断开；第三次
  （101.1s）成功保持连接，101.6s 收到 notify 订阅。期间设备在等待/配对页之间切换。
  这不是新 UI 的页面逻辑；属于蓝牙重新配对/重连时序，需继续观察是否和旧绑定/Windows
  侧插件 helper 状态有关。
- **真实 DSH 数据已显示在新版用量页**（`device-redesign-usage.png`，Iris 截屏，
  无 `SIM` 徽标）：
  - 页面 2/3：「用量」31px、Token **404M**、`会话 1 · 运行中 1 · 待审批 0`、
    上下文 **59%**、`622K / 1.05M`、时钟 **17:55**；
  - 这同时验证了 24px/68px/40px 中英数字、Bold 页标题、进度条、固定页脚与箭头。
  - 截图时页面在 `2 / 3` 而不是初始 `1 / 3`；Iris 截图本身不发送触摸，因此页面切换
    已在现场通过触摸/滑动发生（PageFlow 的选中页也由 `get_page` 回读更新）。本轮脚本
    没有注入触摸，不能据此单独归功于某个箭头或某次滑动。
- 实机截图保存在 [`screenshots/`](screenshots/)：
  `device-redesign-waiting.png`、`device-redesign-usage.png`。首轮 `device-*.png`
  仍保留为旧 UI 历史证据。

## 本轮遇到的 Iris 现象

- 刷机后第一张 `screenshot` 成功；BLE 重连成功后的第一次 `screenshot` 返回
  `504 device request timed out`，约 8 秒后重试成功（就是上面的用量页）。
- 随后再次调用 `device-status` / `screenshot` 又出现 504/超时；`iris logs --snapshot`
  仍能取到日志，最新日志仍停在成功连接的
  `encrypted=1 bonded=1` / `tx subscribe notify=1`，未见 panic/看门狗/重启记录。
- 这与首轮记录的 Iris USB 控制链路间歇超时现象一致，根因仍未确认；**不要**把
  `iris` 504 直接当成新 UI 或固件崩溃。设备侧当前最后可确认状态：新 boot、BLE 已
  加密订阅、真实 DSH 数据已显示；之后 Iris 控制通道不可用时的设备状态未再采样。

![真实 DSH 数据上的新版用量页](screenshots/device-redesign-usage.png)

## 尚未在本轮实机复测

- 新审批页的 Allow Once / Deny 触摸回传、长提示省略、配对码页和连接页的真实截图；
  连接页已在纯色版上实拍（`device-solid-final.png`）；审批/配对码页的实机触摸回传
  尚未重新执行一轮完整审批（Host 10/10 与旧版实机验证过逻辑）。
- 新 UI 的长时间运行、反复滑动/断线重连、内存与任务栈高水位（`iris memory` 没再调用，
  避免再次卡住控制链路）。
- Iris USB 间歇超时的根因；旧版记录里的 TE 调度警告 / GPIO ISR 日志仍未处理。

## 后续：纯色背景版与数据线

- 用户确认“串口频繁断联再连上”是**数据线问题**；换线后 COM6/COM7 与 USB 复合设备
  稳定出现，Iris 可正常 claim / 截图，之前无法解释的 USB endpoints offline 也在换线后
  消失。此前 Iris 间歇超时是否同因尚未证实，继续观察。
- 纯色版（移除 `bg` 渐变与两个装饰圆、`screen_bg=#0B0F17`）在 18:22 安装成功：
  `ota_0.bin` 2,052,400 B SHA-256 `f348e5a4…e85df`、`ui_apps.bin` 863,760 B
  `d4f9fbf1…4f1b92`、安装包 1,892,968 B `9b9a57b4…9e14da`；分区健康。
- 实机确认（`device-solid-connection.png`，18:22；`device-solid-final.png`，18:28）：
  纯色深底、无任何圆/渐变；`已连接 / 已绑定 / 已同步`、BLE NUS · v2、Buddy 1.0.0；
  截图时已完成加密订阅（未再出现 17:53 时的初次重新配对周期）；真实数据持续刷新
  （453M/67% → 462M/68%，时钟 18:22 → 18:28）。截图时设备在 `3 / 3` 连接页（用户现场
  翻页），实证页脚箭头/滑动在设备上生效。

## 证据文件

- 安装日志：`D:\esp\buddy-system-update-redesign.log`
- 构建日志：`D:\esp\buddy-build-redesign1.log`
- 刷机后状态：`D:\esp\buddy-device-status-redesign.json`
- 设备日志：`D:\esp\buddy-logs-redesign-final.log`
- 截图：`D:\esp\buddy-redesign-after-flash.png`（等待页）、
  `D:\esp\buddy-redesign-connected3.png`（用量页）
- 产物：`build/buddy.bin` 2,052,400 B（SHA-256 `8db3e18e…f750d5`）、
  `build/ui_apps.bin` 864,336 B（`fb76a67b…73d4ba`）、
  `build/buddy-system-update.irisfw` 1,893,046 B（`5987698f…95de7`）。

### 纯色版（18:22）证据

- 安装日志：`D:\esp\buddy-system-update-solid.log`
- 设备状态：`D:\esp\buddy-solid-device-status.json`（`boot_id=6402614643915346717`）
- 截图：`D:\esp\buddy-solid-boot.png`（18:22 连接页）、
  `D:\esp\buddy-solid-current.png`（18:28 连接页）；已复制为
  `docs/screenshots/device-solid-connection.png`、`device-solid-final.png`
- 产物：`build/buddy.bin` 2,052,400 B（SHA-256 `f348e5a4…03e85df`）、
  `build/ui_apps.bin` 863,760 B（`d4f9fbf1…54f1b92`）、
  `build/buddy-system-update.irisfw` 1,892,968 B（`9b9a57b4…dd9e14da`）

## v1.1.0：BMI270 自动旋转的调试过程（历史）

完整过程、官方来源和最终结果见 [`imu-auto-rotate.md`](imu-auto-rotate.md)。

- 初版新增 `app_orientation`（BMI270 I2C0 0x69，50 Hz）与
  `app_display_rotate()`（GSP pause → BSP MADCTL/touch → resume → flush）；连接页固件
  标签升级为 `Buddy 1.1.0`，`project` 与 `CONFIG_APP_PROJECT_VER` 均为 1.1.0。
- 构建/安装：`buddy.bin` 2,130,336 B SHA `126ab662…45d401a8`；`ui_apps.bin` 863,760 B
  SHA `4eedb73c…3f91e2eb`；`buddy-system-update.irisfw` 1,938,146 B SHA
  `4b232694…22b4c54c`；两次 `system-update` 均 `succeeded` / healthy。当时
  `app_version=1.1.0`、`boot_id=15031094739402044375`。
- 首次方向测试：用户顺时针转 90° 后，日志
  `device=90 deg CW -> display=270 deg`、`CO5300 rotation set to 270`、GSP
  pause/resume 均成功；但用户看到标题在右侧（需顺时针歪头看），方向错误。期间数据线
  被转动带脱导致 USB/COM 消失，重插/开机后恢复；不是固件崩溃。
- 已把映射改为 `display = device CW` 并重新刷机。日志确认新固件启动后 `theta≈6°`、
  显示 0°；用户选择先结束手动测试，**修正后的 90° 方向和平放陀螺仪旋转尚未再次
  目视确认**。Iris 截图是面板传输前的逻辑像素缓冲，不能验证 MADCTL 方向；需看实际面板。
- 当时实拍状态页（`device-v110-status.png`，19:45，真实 DSH 数据）确认
  `app_version=1.1.0` 的纯色 UI、BLE 数据与 IMU 任务（日志每 5 s）都正常工作。

## v1.1.1：官方 presenter rotation（最终）

- **根因**：Vibe Mode / Claw 的官方旋转都在 `esp_display_presenter` 内完成
  （`esp_display_presenter_set_rotation`，quiesce 后整屏刷新），**不旋转物理面板**；
  官方映射为原始加速度 `y>0→0 / x>0→90 / y<0→180 / x<0→270`。我们此前用了 BSP
  `bsp_display_set_rotation()`（MADCTL+touch）并额外加过 +90° 偏移，所以连续两次
  实机都不对。
- 改为：`app_display_init` 创建并借出 presenter；`app_display_rotate`：
  GSP pause → presenter quiesce/set_rotation → GSP resume → flush；删掉 +90° 偏移。
  GSP 触摸路径经 `esp_display_presenter_map_point` 同步旋转。
- 构建：`buddy.bin` 2,105,184 B SHA `615e6f8f…fec1428`；`ui_apps.bin` 863,440 B
  SHA `b3c2ccf0…8ec5f9d`；`buddy-system-update.irisfw` 1,922,310 B SHA
  `6beeb11d…f872d9e4`；GSPB 863,376 B；`project`/`CONFIG_APP_PROJECT_VER`/连接页标签
  均为 1.1.1。
- 实机：`app_version=1.1.1`、`boot_id=17890924548277905316`（用户确认时为
  `14928279159882716580`；之后仅 astyle 格式化并重建刷入，启动日志再次验证四向
  rotation）；presenter 创建
  `contract=PARTITION endpoint=te_compose`。启动移动日志验证
  `raw(-1.10,-0.14,-0.24)→270°`、`raw(0.97,0.11,0.20)→90°`、
  `raw(0.04,1.07,0.30)→0°`，并成功调用
  `esp_display_presenter_set_rotation`（`presenter: runtime rotation=...`）。
  用户确认官方正立（raw≈`(0.00,0.95,0.32)`，rotation 0）下**画面和触摸都正常**。
- 实机截图：[`screenshots/device-v111-status.png`](screenshots/device-v111-status.png)；
  Host 10/10、IMU 36 checks、`gspc diagnose` 0 条诊断。
- 备注：期间多次 `system-update` 因 device data link 暂未就绪失败；`iris restart`
  （或重插/开机）恢复后可正常刷入。数据线转动拉扯也会导致同样的 USB 掉线。

## v1.2.0：顶栏电量 + 审批到达短震/三连音

- 新组件 `app_feedback`：BQ27220 每 10 s 读取（SOC + 电流符号，`current_ma > 0`
  视为充电）；审批到达时候选新 prompt id 触发马达两次 90 ms 脉冲 + ES8311 三连音
  （C6/E6/G6，440 ms，实时生成，无新增 UI 资源）。翻页不震、允许/拒绝不响。
- 顶栏新增三态 `battery_value` / `battery_charging` / `battery_low`；低电阈值 20%
  （未充电）；不可用显示 `--`；SIM 徽标移至 x=208。对象数 113 → 116。
- 构建/安装：`buddy.bin` 2,256,896 B SHA `7cea33ba…8284c`；`ui_apps.bin` 867,472 B
  SHA `85261d84…dbb37`；`buddy-system-update.irisfw` 1,999,345 B SHA
  `9ce4f7ed…e97001`；GSPB 867,408 B；`project`/`CONFIG_APP_PROJECT_VER`/连接页标签
  均为 1.2.0。`iris system-update` → `succeeded 100.0%` / healthy；`boot_id=8088398229474131273`。
- 启动日志：
  ```
  app_feedback: haptic motor ready (GPIO8)
  app_feedback: ES8311 speaker ready
  app_feedback: BQ27220 fuel gauge ready (I2C 0x55)
  app_feedback: battery: 100% 4195 mV +9 mA (charging)
  app_feedback: battery: 100% 4185 mV +0 mA
  ```
  顶栏实机显示 `100%`（`screenshots/device-v120-status.png` /
  `device-v120-usage.png`）。
- 用户实测确认审批到达有短震 + 三连音；翻页、允许、拒绝没有额外反馈（“OK 这次可以了”）。
  设备日志缓冲区在测试期间出现过缺口，未保留 `approval arrived`/`approval cue played`
  行；以用户实机确认为准。
- 自动化：Host **13/13**（新增 `battery_low`/`battery_charging`/`battery_invalid`）、
  IMU 36 checks、`gspc diagnose` 0 条；实机低电/充电态仅由 Host 与日志验证，低电
  UI 未在真机放电到 20% 以下。
- 已知：BQ27220 的 BSP 临时 CEDV profile 按 80 mAh 标定，本机 65 mAh，SOC 是估算；
  未加亮度/自动息屏/AI 键/麦克风/磁力计/NAND/Wi-Fi；完整未用硬件见
  [`hardware-audit-v1.2.md`](hardware-audit-v1.2.md)。

## v1.3.0：AI 键息屏/唤醒（最终）

- 新组件 `app_controls`：GSP 20 ms timer 轮询 AI 键 GPIO7（低电平有效），40 ms
  去抖，按下沿切换 `app_buddy_set_screen_asleep()`；`main` 在 controller 后启动。
- `app_buddy` 新增 `sleep_layer` 逻辑：最顶层纯黑 + 暗提示 `按 AI 键点亮`；
  息屏时隐藏 main/waiting/pairing/prompt/result 并让 `main_visible`/
  `prompt_interactive=false`，触摸不可翻页/审批；BLE、IMU、电量与提示任务继续。
- `app_buddy_ble.c`：新 live prompt 到达且处于息屏 → 先自动唤醒屏幕，再触发已有
  短震+三连音并显示审批页；stale/同一 prompt 重开不自动亮屏。
- 构建/安装：`buddy.bin` 2,257,680 B SHA `aaac0bda…b536d`；`ui_apps.bin`
  869,008 B SHA `538ad1c1…dbbf35f`；`buddy-system-update.irisfw` 2,001,041 B SHA
  `7b485126…5c0f1e`；GSPB 868,944 B；`project`/`CONFIG_APP_PROJECT_VER`/连接页标签
  均为 1.3.0；`iris system-update` → `succeeded 100.0%` / healthy；
  `boot_id=17551654675912553480`（用户确认时 `6232313881005826334`；astyle
  格式化重建复刷）。
- 实机日志：
  ```
  I (2335) app_controls: AI key ready (GPIO7, active low): short press toggles screen sleep/wake
  I (33355) app_controls: AI key: screen sleep
  I (35525) app_controls: AI key: wake screen
  ...
  I (109295) app_controls: AI key: screen sleep
  I (110885) app_controls: AI key: wake screen
  ```
- 用户确认三项均正常：AI 键息屏/再按回到原页面；息屏时触摸不翻页/不误触审批；
  息屏时新审批到达自动亮屏显示审批页并短震+三连音。BLE 在息屏期间继续更新。
- 自动化：Host **14/14**（新增 `asleep` 场景：`sleep_layer` 可见，全部交互层隐藏）；
  IMU 36 checks；`gspc diagnose` 0 条；`idf.py build` 成功。
- 已知：这是显示休眠（纯黑 sleep 层，隐藏交互层），不是 MCU 深睡/面板 Display Off；
  无亮度、自动息屏超时、触摸唤醒、长按/双击；屏幕黑像素不发光但 GSP/BLE/IMU 仍运行。

## v1.4.0：顶部下拉设置（亮度 / 到达震动 / 提示音，最终）

- 需求：新增设置界面调整屏幕亮度、震动开关、提示音开关；设置页从原有三页**从上往下
  滑出**、**从下往上滑退出**。
- UI：`settings_drawer`（GSP 原生 top-edge Drawer，全屏 480）含显示亮度 Slider
  （20–100，默认 80%）、到达震动 Toggle、提示音 Toggle、数值/范围/自动保存提示；
  主界面顶部加暗的 `settings_pull_handle`（x=216,y=8）。对象 118 → **140**；
  连接页 `Buddy 1.4.0`；`project`/`CONFIG_APP_PROJECT_VER` 均 1.4.0。
- 交互：三页任意位置顶边下拉打开；上滑关闭回原页；打开时底层 PageFlow 被禁用
  （横向滑动/点页脚无动作）；新审批到达自动关闭 Drawer 并显示审批页；AI 键息屏层
  盖住设置且 Drawer 被禁用（息屏顶部下拉无效）；唤醒回到设置页。
- 亮度：GSP Pause → `bsp_display_brightness_set()`（CO5300 0x51）→ resume → flush，
  在 main 显示生命周期任务串行执行；slider `value` 预览合并、`release` 提交并保存；
  启动按 NVS 值经同一路径应用。默认 80%（此前固定 60%，故更亮；可调低）。
- 开关：`app_feedback` 播放到达 cue 前读 `app_settings`；震动/提示音分别独立关闭，
  都关则跳过；翻页不震、允许/拒绝不响、低电不响的规则未变。三项存自有 NVS
  namespace `buddy_settings`，不改 `vibe_prefs`/`sysmeta`。
- 构建/安装（最终 astyle 后）：`buddy.bin` 2,264,480 B SHA
  `0620f14b…89ec8a10`；`ui_apps.bin` 884,112 B SHA `b8b7ccdc…1612b768`；
  `buddy-system-update.irisfw` 2,013,300 B SHA `a6a43053…f7870b28`；GSPB 884,048 B
  （1 MiB 余 164,464 B / 15.7%）；`idf.py` → `BUDDY_BUILD_EXIT=0`；
  `gspc diagnose` 0 条；`iris system-update --skip-build` → `succeeded 100.0%` /
  `healthy`；最终 `boot_id=16000846468503903158`、`app_version=1.4.0`、
  `firmware_mode=normal`、`reset_reason=3`。
- 用户亲手确认全部正常（确认时构建 `boot_id=12104239937020663336`）：
  ① 状态/用量/连接任一页顶边下滑拉出设置，上滑收回并回原页；
  ② 拖动亮度条时数值与屏幕亮度实时变化，调到非 80 后重启保留；
  ③ 关“到达震动”后新审批只响不震；关“提示音”后只震不响；两者都关则都不；重启保留；
  ④ 设置打开时新审批到达，设置自动收起并显示审批页。
- 实机日志：
  ```
  I (75386) esp_gsp: drawer gesture begin: ... open=0 ... delta=(0,19)
  I (75636) esp_gsp: drawer gesture release: ... commit=1
  I (76336) esp_gsp: drawer gesture begin: ... open=1 ... delta=(-3,-23)
  I (76546) esp_gsp: drawer gesture release: ... commit=1
  I (4386) S31-Mosaico-LCD: CO5300 brightness set to 80%
  I (4436) gsp_board: display brightness set to 80%
  ```
  最终 astyle 重建复刷后的启动日志出现 `gsp_board: display brightness set to 53%`，
  证明用户测试时保存的非 80% 亮度经 NVS 跨刷机保留。`app_settings` 的启动详情日志
  在本轮先前的日志缓冲中未保留，但亮度 53% 与用户对两个开关重启保留的确认互相印证。
- 自动化：Host **16/16**（新增 `settings`、`settings_prompt`；`asleep` 增加息屏顶边
  下拉无效断言）；IMU 纯逻辑 36 checks；`pre_commit` 全部通过（astyle/ruff 只重排
  app_buddy.c 两行续行与生成器一处长行；格式化后重新构建并复刷）。
- 已知限制：无自动息屏超时/自动亮度/触摸唤醒/MCU 深睡；设置只有三项；无音量/震动
  强度；亮度预览经 GSP pause/resume，拖动时可能有轻微全屏重绘；松手值必应用。
