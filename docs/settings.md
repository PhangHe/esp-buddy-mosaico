# 设置抽屉：亮度 / 到达震动 / 提示音（v1.4.0，2026-12-26）

三项新设置通过屏幕顶部的 **Drawer** 进入：

- **从上往下滑**：在主界面三页（状态 / 用量 / 连接）任意一页，从屏幕最上沿向下拖动，
  设置页随手指从顶部滑出；松手后吸附到全屏。
- **从下往上滑**：在设置页任意位置向上拖动，抽屉向上滑出并收回到原来的那一页。
- 设置页是纯全屏 sheet，覆盖三页与顶栏；打开期间不能操作底下的页面。
- 主界面顶部新增一条很细的拖拽提示条（`settings_pull_handle`，x=216、y=8），
  告诉用户可以下拉；它很暗，不抢内容。

## 设置项

| 设置 | 控件 | 默认 | 行为 |
|---|---|---:|---|
| 显示亮度 | 水平 Slider，min 20 / max 100 | 80% | 拖动时数字实时更新并立即预览；松手保存；启动时恢复上次值 |
| 到达震动 | Toggle | 开 | 只控制**审批到达**的两下短震；关掉后到达无震动 |
| 提示音 | Toggle | 开 | 只控制**审批到达**的三连音；关掉后到达无声音 |

- 两项自动化反馈的既有约定不变：**翻页不震动**，**允许/拒绝不出声音**；
  这两项开关只影响“审批到达”这一事件。把两者都关掉时提示 cue 会记录 skipped。
- 设置**自动保存**（界面底部有提示），掉电/重启后恢复。
- 存储使用应用自己的 NVS namespace `buddy_settings`：
  `brightness` (u8)、`haptics` (u8)、`sound` (u8)；不读写 Vibe Mode 的
  `vibe_prefs`/`sysmeta`，不覆盖 BLE bonding。写失败只记日志，内存值仍生效。
- 亮度值允许 20–100；0 不允许（避免黑屏找不到控件）。

## 亮度生效路径

亮度属于显示生命周期，由 `main` 任务串行执行：

1. `app_buddy` 的 slider 事件 → main 注册的 listener：
   - `value` → `app_display_request_brightness(percent)`（合并最新值，非阻塞）；
   - `release` → 同样的 request + `app_settings_set_brightness()` 持久化。
2. main 循环取走最新请求并调用 `app_display_set_brightness()`：
   `esp_gsp_esp_lcd_pause()` → `bsp_display_brightness_set(percent)`（CO5300 0x51）
   → `esp_gsp_esp_lcd_resume_paused()` → `esp_gsp_flush()`。
3. 初始亮度在启动后同样经该路径应用（`app_settings_start()` 读 NVS → `main` 请求）。
4. 亮度预览与旋转共用同一个 main 生命周期所有者，不会并发 pause/resume。
   拖拽时多次预览会合并；松手提交最终值。

## 交互与叠加层

- 设置使用 GSP 原生 `drawer`（`settings_drawer`，edge=top，h=480，enabled）。
  Drawer 自己处理边缘下拉、拖动接管与回弹；`enabled` 由控制器动态维护：
  - 只有“醒着且主界面三页活跃”时才启用，所以从审批页/等待页/配对页不能拉出设置；
  - 息屏时禁用（AI 键熄屏后，顶部下拉不会在背后打开设置）；
  - 设置打开或拖动中，`main` 的 PageFlow 被动态禁用（`gsp_buddy_pages_set_enabled(false)`），
    防止横向滑动在抽屉背后切页；抽屉完全收起后恢复。
- 设置使用全屏 Drawer；底层页面隐藏于其后。所有滑出/收回动画由 GSP Drawer 处理。
- 新审批到达时，控制器立即关闭已打开的 Drawer（不显示动画），显示审批页并触发
  短震/三连音（若此前在 AI 键息屏，则先自动亮屏）；审批结束后回到主页面。
- AI 键息屏时如设置页仍打开：纯黑 sleep 层盖在最上面，抽屉被禁用；再按 AI 键回到
  设置页（抽屉仍开着）。
- 亮度设置不在主界面顶栏显示，只在设置页内显示当前百分比。

## 场景 / 组件

- `tools/buddy_ui_generate.py`：新增 `settings_drawer` + 22 个对象：标题、关闭提示、
  亮度滑块与数值、范围标签、两张开关卡片、底部自动保存提示；主界面增加
  `settings_pull_handle`。总对象 118 → **140**。连接页版本 `Buddy 1.4.0`。
- `app_buddy`：
  - 新 API：`app_buddy_set_settings()` / `app_buddy_set_settings_listener()`；
  - 事件：`brightness_preview`、`brightness_commit`（arg 为 20–100）、
    `haptic_switch_changed`、`sound_switch_changed`；
  - `on_component_event()` 订阅 `settings_drawer` 的 GSP Drawer 状态，维护
    PageFlow/Drawer 的 enabled 门控；`apply_screen_layers()` 在离开主界面时关闭抽屉；
  - brightness value 文本 label 由控制器更新。
- 新组件 `app_settings`：NVS 读取/写入 + 内存快照（默认 80%、震动开、提示音开）。
- `app_display`：新增 `app_display_request_brightness()` /
  `app_display_take_brightness()` / `app_display_set_brightness()`；亮度应用走
  pause → BSP 亮度 → resume → flush。
- `app_feedback`：播放审批到达 cue 前读取 `app_settings`；
  `haptics=false` 时跳过马达脉冲，`sound=false` 时跳过扬声器打开/播放。
- `main`：NVS 后 `app_settings_start()`；注册 settings listener；启动时把
  `app_buddy_set_settings()` 和初始亮度请求入队；主循环每 20 ms 轮询亮度与方向。
- 新 Host 场景：`settings`（下拉打开、水平滑动/点底层无反应、两开关、亮度拖到 20%、
  上滑关闭并确认仍在原页）与 `settings_prompt`（打开设置后审批到达，抽屉自动关闭并
  显示审批页）。所有 Host 场景共 **16** 个。

## 验证

- Host：`tests/run_sim_scenarios.py` **16/16**；`settings` 场景确认 slider 值到 20、
  `brightness_commit` arg=20、两个 toggle checked=false、关闭后 `page_status` 仍可见；
  `settings_prompt` 确认审批出现时 Drawer 自动收回到 0。
- 真机（**用户亲手确认全部正常**，2026-12-26 晚）：
  - 状态/用量/连接任一页从屏幕最上沿下滑可拉出设置，上滑可收回并回到原页；
  - 拖动亮度条时数值与屏幕亮度实时变化；调到非 80 后重启保留；
  - 关闭“到达震动”后新审批只响不震；关闭“提示音”后只震不响；两者都关则都不；
    重启后两个开关状态保留；
  - 设置打开时新审批到达，设置自动收起并显示审批页。
- 实机日志捕到用户设置抽屉手势（`drawer gesture begin/release ... open=0→1` 与
  `open=1→0`）以及启动亮度应用：
  `gsp_board: display brightness set to 80%`（bootloader 先设 60%，应用按保存值 80 应用）。
- 用户确认时的构建是 `boot_id=12104239937020663336`；pre-commit 的 astyle 只重排两行
  续行缩进后重建复刷为 `boot_id=16000846468503903158`（`app_version=1.4.0`、
  `firmware_mode=normal`、`reset_reason=3`）。最终构建启动日志显示
  `gsp_board: display brightness set to 53%`，即用户测试时保存的亮度经 NVS 跨刷机保留；
  Drawer/反馈逻辑与已确认构建相同。
- 亮度/开关的 NVS 持久化由用户实机重启验证；Host 没有 NVS。

## 限制 / 未做

- 没有自动息屏超时、自动亮度或屏幕休眠中的亮度记忆（除保存的亮度）。
- 震动/提示音开关只影响审批到达；翻页、允许/拒绝永远无触觉/声音。
- 没有音量、马达强度、语言等其它设置；没有长按/双击 AI 键。
- 亮度预览采用 GSP pause/resume，拖动时可能有一次轻微全屏重绘；松手值必定应用。
- 低电不发声；电量计精度说明见 `feedback-and-battery.md`。
- 初始默认亮度 80% 会比此前固定 60% 的观感更亮；可在设置中调低，保存后重启保持。
