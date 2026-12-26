# 实机测试记录 — 2026-12-24

首轮 ESP-Mosaico 实机验证（用户明确同意后进行）。本轮验证了安装、真实 BLE 连接、
实时 DeepSeek Harness 数据、配对/自动重连，以及**真实审批的 Allow Once 与 Deny 触摸
回传**；同时记录了两个仍待排查的实机问题。

> 本文件保留 **2026-12-24 旧 UI** 的首轮记录；2026-12-26 已换成大字三页版并再次刷机，
> 新版启动/真实数据验证与已知问题见
> [`real-device-test-2026-12-26.md`](real-device-test-2026-12-26.md)。

环境：ESP-Mosaico（ESP32-S31，480×480 CO5300 触摸屏），Device ID
`4553502d4952495301001c2904d44700`，Windows 11 x64，DeepSeek Harness
`0.3.0-rc.4`（desktop profile），`dsh-esp32-buddy` v0.6.0。

## 安装

1. 设备以 Vibe Mode Recovery 上线；清理昨晚遗留的失效归属后 `device-status`
   确认 `firmware_mode=recovery`、`state=idle`、`boot_id=12909086305262264853`。
2. 执行 `python mosaico.py iris system-update --project projects/buddy`：
   - bundle：`build/buddy-system-update.irisfw`，1,672,164 字节，SHA-256
     `48EE427A…39FDE8`；
   - `ota_0.bin` → 0x210000，2,050,720 字节，SHA-256
     `ad46b79c34c481a5b1bdaa17e437d36c855083a5522f6a986a70cda79099acc9`；
   - `ui_apps.bin` → 0xf00000，715,024 字节，SHA-256
     `ada8bf4ecde3f683d0705dccf38f6e47e7af7708c5d085fb38e9111ab8349a57`；
   - `system update: succeeded`、`validation: target firmware and system partitions are healthy`。
3. 重启后设备为 `firmware_mode=normal`、`project_name=buddy`、`app_version=1.0.0`。
   启动日志：`ui_bundle: Mapped ui_apps GSPB: 714960 bytes, scenes=1`、
   `gsp_board: GSP present target 480x480 RGB565 TE=on GPIO=43`、
   `esp_gsp_esp_lcd: UI live: 1 scene(s), 480x480`、
   `esp_desktop_buddy_transport_ble: advertising as DeepSeek-Mosaico`、
   `buddy_ble: BLE peripheral DeepSeek-Mosaico ready`、
   `mosaico_buddy: ESP Buddy ready`。

实机画面（首次启动等待配对）：

![实机等待配对](screenshots/device-waiting.png)

## BLE 配对、连接与数据

- 配对前设备只广播等待页。Windows 还没有 DeepSeek-Mosaico 配对记录时，插件扫描
  无法建立加密连接；日志可见多次连接后因安全未完成而断开（NimBLE reason 531/534）。
- 用户在 Windows **设置 → 蓝牙和设备 → 添加设备 → 蓝牙** 中配对；设备屏幕显示六位
  码，随后连接日志：
  - `ble connected conn_handle=0`
  - `encryption change status=0 encrypted=1 bonded=1`
  - `tx subscribe notify=1`，`mtu updated to 256`
- 配对后设备按绑定自动重连；设备重启后无需重新在 Windows 配对，日志显示再次
  `encrypted=1 bonded=1` + `tx subscribe notify=1`。
- 真实 DSH 数据（无 `SIM` 徽标）在设备上持续更新。例子：

| 时间 | SESSIONS / RUNNING / WAITING | TOKENS | CONTEXT | 状态/消息 |
|---|---|---|---|---|
| 09:11 | 3 / 1 / 0 | 417M | 43% · 451K / 1.05M | WORKING / working |
| 09:13 | 3 / 1 / 0 | 423M | 45% · 477K / 1.05M | WORKING / working |
| 09:38 | 4 / 1 / 0 | 469M | 57% · 600K / 1.05M | WORKING / working |

  活动条目出现真实测试会话：`session-running`、`session-idle` 等；新测试会话打开后
  SESSIONS 从 3 变 4。时钟同步为本地时间（09:11 → 09:38）。

![实机实时数据](screenshots/device-dashboard.png)

## 真实审批与触摸

用一个临时 DSH 会话（标题：`用 pwsh 创建测试目录并写入文件`；工作区：默认工作区；
模型：DeepSeek-V4.1-Flash；访问模式：**仅可查看**）触发真实的写文件审批。测试文件都
在 `D:\esp-mosaico-buddy-test\`，是本次测试创建的一次性文件。

| 轮次 | 请求 | 设备触摸 | 结果 |
|---|---|---|---|
| 1 | 写 `deny-test.txt`（内容 `esp-buddy-deny-test`） | 用户触摸 **Allow Once** | 09:15:08 文件创建，19 字节；DSH 会话完成 |
| 2 | 写 `deny-test-2.txt`（内容 `esp-buddy-deny-2`） | 用户触摸 **Allow Once** | 09:23:56 文件创建，16 字节；DSH 会话完成 |
| 3 | 写 `deny-test-3.txt`（内容 `esp-buddy-deny-3`） | 用户触摸红色 **Deny** | 文件不存在；DSH 测试会话回复“未完成：写入权限请求被拒绝。” |

第 2 轮设备上的真实审批页（`pwsh`、自动换行的中文说明、`Allow Once` / `Deny` 按钮）：

![实机真实审批页](screenshots/device-approval.png)

补充证据：

- 第 3 轮设备日志出现：
  `I (97571) buddy_ble: permission deny for prompt p_87e4d9863167f5ea300122f15c75d760`
  （该次启动的 Deny 回传；boot_id `9698393418043463474`）。
- 前两轮设备为旧启动周期，日志已被重启清掉，但文件创建时间、内容、用户目视确认和
  DSH 会话完成共同证明 Allow Once 回传成功。
- Deny 之后设备回到实时仪表盘；截图见
  [`screenshots/device-final.png`](screenshots/device-final.png)。
- 审批页由设备实际渲染后由 Iris 截取（480×480 像素缓冲），用户同时目视确认并触摸了
  实体屏幕；这份证据不是 Host 模拟器生成的。

## 观察到的实机问题（待后续排查）

1. **审批提示出现/操作后 Iris USB 控制链路间歇超时。** 多次在审批流程期间
   `mosaico.py iris screenshot` / `device-status` 返回 `504 device_timeout`、
   `Iris 0.2 not ready; raw capture continues` 或
   `device_timeout: device has not completed identity validation; ownership is retained`。
   等待并重启 Iris Gateway 会话、或物理重启设备后恢复；恢复后 BLE 绑定自动重连，
   数据/审批功能正常。**根因尚未确认**（Iris Gateway / USB / 固件任务负载均需排查）；
   这不是 BLE 审批回传失败，但影响通过 Iris 自动截图/诊断。
2. **`task_stack_free_min_bytes` 的误读（已订正）。** 代码复审确认该字段只来自 Iris
   worker 的 `uxTaskGetStackHighWaterMark2(NULL)`，worker 栈为
   `CONFIG_ESP_IRIS_TASK_STACK_SIZE=3328`；1,592–1,752 B 空闲约剩一半，并不是系统
   最小栈或 GSP/Buddy/NimBLE 余量。`free_internal` 约 131–135 KiB
   （`min_free_internal` 83,812 B），SPIRAM 约 30.5 MiB 空闲，`crash_count=0`；
   `iris memory` 两次因 Gateway request failed 未返回明细。GSP render task、Buddy
   core、NimBLE host 的独立高水位仍待测量；当前没有栈溢出证据。
3. 启动日志出现多条 `present_te: TE schedule=overrun/end edge=fall ... no safe
   full-frame window` 警告（CO5300 TE 调度）；画面显示与触摸正常，是否需调整 BSP TE
   配置待查。
4. 启动日志有 `E gpio: gpio_install_isr_service(568): GPIO isr service already
   installed`（BSP/touch 初始化顺序），触摸仍工作；非 Buddy 逻辑引入，可在后续清理。

## 复现/证据文件

- 截图在 [`screenshots/`](screenshots/)：`device-waiting.png`、`device-dashboard.png`、
  `device-approval.png`、`device-after-allow.png`、`device-after-reset.png`、
  `device-final.png`。
- 原始日志（本次会话临时目录，不入库）：`D:\esp\buddy-device-logs-*.log`、
  `D:\esp\buddy-logs-final.log`、`D:\esp\buddy-system-update.log`、
  `D:\esp\buddy-screenshot-*.log`。
- 一次性测试文件：`D:\esp-mosaico-buddy-test\deny-test.txt`、
  `deny-test-2.txt`（保留供查看；`deny-test-3.txt` 不存在）。
- 临时 DSH 测试会话仍留在侧边栏，可删除；当前会话的权限未被修改。

## 之后的代码复审

首轮实机之后做了独立逻辑复审并修复了若干边界问题（tap-time prompt id 绑定、
stale prompt、失败重开、context 超窗口文本、Host passkey/重连、清理 UAF 等）。记录在
[`code-review-2026-12-24.md`](code-review-2026-12-24.md)。**修复版只完成 Host 9/9 场景
与固件编译，当时没有单独刷到设备；以上实机证据属于首轮构建**（`buddy.bin` 2,050,720
字节，SHA-256 `AD46B79C…9099ACC9`）。随后 2026-12-26 的大字三页版刷机已包含这些修复
并重跑 Host 10/10；见 [`real-device-test-2026-12-26.md`](real-device-test-2026-12-26.md)。
