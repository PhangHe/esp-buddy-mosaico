# AI 键息屏/唤醒（v1.3.0，2026-12-26，已实机确认）

AI 功能键（GPIO7，低电平有效）现在用于 **屏幕休眠切换**：

- 屏幕亮着时，**短按 AI 键 → 息屏**；
- 息屏时，**短按 AI 键 → 点亮；回到息屏前的界面**（主页面或审批页等）；
- **生效在按下沿**（40 ms 去抖）；长按不额外触发；开机时若按键已按住，需先松开
  再按一次；
- 不是 MCU 深睡/关机：BLE、NVS、IMU 自动旋转、电量计、审批状态与到达提示音/
  震动仍在后台运行；只关闭显示与触摸交互。

## 息屏表现

- 新增最顶层 `sleep_layer`：480×480 纯黑，加一行很暗的提示 `按 AI 键点亮`。
- 息屏时控制器隐藏 **main / waiting / pairing / prompt / result** 所有交互层，
  并让 `main_visible=false`、`prompt_interactive=false`；触摸不会翻页，也不能在
  看不见的审批页上误触允许/拒绝。
- BLE 10 Hz 状态仍在更新（文本/可见性缓存照常刷新，只是图层被隐藏）；唤醒时
  `app_buddy_set_screen_asleep(false)` 会按最新状态立即恢复对应图层。
- **审批到达自动亮屏**：`app_buddy_ble.c` 检测到新的 live prompt id 时，若当前
  息屏则先唤醒屏幕，再排队“短震 + 三连音”；随后 `app_buddy_apply` 显示审批页。
  同一 prompt id/重开/stale 不自动亮屏。没有新审批时，息屏会一直保持到按 AI 键。
- 息屏不改变屏幕方向；IMU 仍按原规则输出 presenter rotation（若睡着时转动设备，
  唤醒后是当前正确方向）。
- 没有自动息屏超时、没有亮度调节、没有屏幕关闭时的触摸唤醒。

## 实现

- `components/app_controls/`：`app_controls_start(ui, controller)` 在 GSP 上注册
  20 ms timer，轮询 AI 键（`BSP_BUTTON_AI_GPIO`/`BSP_BUTTON_ACTIVE_LEVEL`，40 ms
  去抖）；回调运行在 GSP render task，调用
  `app_buddy_screen_asleep()` / `app_buddy_set_screen_asleep()`，无跨任务竞争。
- `app_buddy` 新公开 API：
  `void app_buddy_set_screen_asleep(handle, bool);`
  `bool app_buddy_screen_asleep(handle);`
  控制器保存 `want_*` 逻辑可见性与 `screen_asleep`；`apply_screen_layers()` 计算
  实际可见性 = `want && !asleep`，并控制顶层 `sleep_layer`。
- `tools/buddy_ui_generate.py`：在 result layer 后新增顶层 `sleep_layer` +
  `sleep_hint`；对象总数 116 → 118；连接页版本 `Buddy 1.3.0`。提示文字用
  `按 AI 键点亮`（因 `charset_buddy.txt` 没有“唤/屏”字形而刻意避开）。
- `app_buddy_ble.c`：新审批到达且息屏时自动唤醒屏幕并记录日志，再触发已有
  `app_feedback_approval_arrived()`。
- `main.c`：在 `app_buddy_create()`、`app_feedback_start()` 后调用
  `app_controls_start()`；失败只告警，不影响 UI/BLE/旋转。
- 无新增字体/图片/二进制资源；`app_controls` 只有一个小 timer。

## 验证

- Host 模拟器：新增 `asleep` 场景（`BUDDY_DEMO_STAGE=asleep`）验证 `sleep_layer`
  可见、main/waiting/prompt/result/page 全部隐藏；**14/14** 场景通过；截图
  `docs/screenshots/asleep.png`。
- 固件/实机：`app_version=1.3.0`、`boot_id=17551654675912553480`（用户确认时为
  `6232313881005826334`；之后仅 astyle 格式化后重建复刷）、
  `firmware_mode=normal`；`GSPB 868,944 B`、`ui_apps.bin 869,008 B`、
  `buddy-system-update.irisfw 2,001,041 B`。
  启动日志：`app_controls: AI key ready (GPIO7, active low): short press toggles screen sleep/wake`；
  实测日志成对出现 `AI key: screen sleep` / `AI key: wake screen`（33.3→35.5 s、
  36.3→37.1 s、37.7→40.5 s、109.3→110.9 s）。
- **用户确认三项均正常**：
  1. 亮屏时短按 AI 键 → 纯黑 + 暗提示；再按 → 回到原页面；
  2. 息屏时点屏幕不会翻页，也不会误触隐藏的审批按钮；
  3. 息屏时触发新审批 → 自动亮屏并显示审批页，同时短震 + 三连音。
  BLE/电量后台继续更新（日志可证）；审批自动亮屏由用户实测确认。

## 限制

- 不是 MCU deep sleep；屏幕为纯黑（AMOLED 黑像素不发光）但显示控制器/GSP、BLE、
  IMU 仍在运行。若需要真正深睡（断 BLE、唤醒重启）或自动息屏超时，另行设计。
- 没有亮度调节；没有“息屏时只亮时间/电量”的息屏显示；没有长按/双击动作。
- 息屏期间不能进行审批操作；审批到达会自动亮屏，所以不会漏掉新审批。
