# IMU 自动旋转（v1.1.1，2026-12-26）

ESP Buddy 用板载 **Bosch BMI270（I2C0 `0x69`，共享中断 GPIO2）** 做四向屏幕
自动旋转。v1.1.1 按 **官方 Vibe Mode 的 presenter 旋转实现**重做并实机确认：
官方正立（原始加速度 `y > 0`）时标题朝上，画面与触摸位置一致。

代码位于 [`components/app_orientation`](../components/app_orientation/README.md)，
显示事务在 `app_display_rotate()`，主任务串行执行。

## 最终行为（官方 Vibe Mode 规则）

直接读 **原始 BMI270 加速度**（不做坐标变换）：

| 原始加速度 | presenter rotation |
|---|---:|
| `y > 0` | **0°**（官方正立） |
| `x > 0` | 90° |
| `y < 0` | 180° |
| `x < 0` | 270° |

- 仅当 `|z| < 0.80` 才判方向；主轴须超过另一轴 **1.7 倍**；候选需保持 **300 ms**；
- 平放或斜放（无主轴满足条件）保持上一个方向；**没有陀螺仪平放跟踪**；
- 这是官方 `vibe_device.c` 的原样映射，**没有额外偏移**。
- 当前未加“触摸期间禁止旋转”的 GSP 层输入门控（官方 Vibe Mode 有自己的
  `vibe_device_policy`）；只在静止 300 ms 后才转，后续可作为优化。
- 转屏不重置页面、审批层或 BLE 连接。

## 旋转路径（官方 presenter 路径）

官方 Vibe Mode 的 `factory_ui_rotate()` 明确要求：

> Rotation stays inside the presenter so transfer and touch transforms share one
> orientation. Do not additionally rotate the physical panel.

Buddy v1.1.1 按此实现：

1. `app_display_init()` 用 BSP 显示目标创建 `esp_display_presenter`，通过
   `esp_gsp_esp_lcd_config_t.presenter` 借给 GSP（GSP 忽略 display target）。
2. 旋转时主任务：`esp_gsp_esp_lcd_pause()` → `esp_display_presenter_quiesce()` →
   **`esp_display_presenter_set_rotation(presenter, degrees)`** →
   `esp_gsp_esp_lcd_resume_paused()` → `esp_gsp_flush()`。
3. **不调用 `bsp_display_set_rotation()`**；CO5300 MADCTL 与 BSP 触摸变换保持
   rotation 0。GSP 的触摸路径会调用 `esp_display_presenter_map_point`，所以画面和
   触摸一起旋转（用户已确认“画面和触摸都正常”）。

参考（官方仓库）：
[factory_ui.c](https://github.com/esp-mosaico/esp-mosaico-utils/blob/8b2a12134b9f90106d220d519093fb184c92fbf2/esp-mosaico-vibe-mode/firmware/vibe-mode/components/app_ui/src/factory_ui.c#L122-L145)、
[vibe_device.c](https://github.com/esp-mosaico/esp-mosaico-utils/blob/8b2a12134b9f90106d220d519093fb184c92fbf2/esp-mosaico-vibe-mode/firmware/vibe-mode/components/app_device/src/vibe_device.c#L202-L218)、
[app_device/README.md](https://github.com/esp-mosaico/esp-mosaico-utils/blob/8b2a12134b9f90106d220d519093fb184c92fbf2/esp-mosaico-vibe-mode/firmware/vibe-mode/components/app_device/README.md#L15-L19)。

## 方向踩坑记录（为什么之前一直不对）

1. **第一版 v1.1.0 用错了层**：调用 `bsp_display_set_rotation()` 改 CO5300
   MADCTL + BSP 触摸；官方实际在 presenter 内旋转。用户反馈画面转了但不对。
2. **第二版加了 +90° 偏移**：误以为 Buddy UI 的 0° 是开机姿态（raw x<0），而
   官方 0° 是 raw y>0，于是把官方角度 +90。实机把设备摆成官方正立
   （raw≈`(0.27, 0.95, 0.52)`）时，代码执行 presenter 90°，用户仍看到“标题在右侧”。
   这证明 presenter 旋转路径本身已生效，但 **Buddy 和官方 UI 的正立基准相同**，
   不应加 90° 偏移。
3. **v1.1.1 最终版**：保留 presenter 路径，删除偏移，使用官方原始轴映射。用户把
   设备放在官方正立（raw≈`(0.00, 0.95, 0.32)`）时，日志
   `orientation=0 deg`、`presenter: runtime rotation=0`，确认**画面和触摸都正常**。
   启动移动过程中日志也验证了 `raw=(-1.10,-0.14,-0.24) → rotation=270`、
   `raw=(0.97,0.11,0.20) → 90`、`raw=(0.04,1.07,0.30) → 0` 四向切换。

> Iris 截图抓取的是面板传输前的 GSP 逻辑像素缓冲，**不能用来判断物理方向**；
> 方向必须看实际屏幕。可用日志 `raw accel -> presenter rotation` 辅助确认。
> 测试期间 USB 线曾被转动带脱，导致 USB/COM 与刷机 data link 暂时不可用；
> 重插/`iris restart` 后恢复，不是固件崩溃。

## 软件结构

- `app_orientation_logic.c`：纯 C 官方规则（无 ESP-IDF 依赖）——`|z|<0.80`、
  1.7× 主轴、300 ms 稳定、平放保持；输出 presenter rotation。
- `app_orientation.c`：BMI270 初始化；50 Hz 任务（4 KiB，优先级 3）；只读加速度；
  单槽队列；首样本/切换/每 5 秒诊断日志。
- `app_display.c`：创建并持有 presenter；`app_display_rotate()` 串行
  pause → presenter quiesce/set_rotation → resume → flush；不碰 BSP 面板旋转。
- `main.c`：`app_orientation_start()` 后主任务常驻，取目标角度并调用
  `app_display_rotate()`（最多 3 次重试）。这是唯一显示生命周期任务。

## 验证

- `python tests/run_orientation_logic.py`：**36 checks, 0 failures**，覆盖官方
  正立/四向映射、启动在 raw x<0 时自动到 270、300 ms 门限、平放保持、1.7× 主轴、
  |z| 门限、候选重置、抖动。
- `python tests/run_sim_scenarios.py`：**13/13 PASS**（v1.2.0 时）；`gspc diagnose` 0 条诊断；
  `idf.py build` → `BUDDY_BUILD_EXIT=0`。
- 实机（v1.1.1，`boot_id=17890924548277905316`，`app_version=1.1.1`；用户确认时
  `boot_id=14928279159882716580`，随后仅 astyle 格式化后重建刷入 178909…，
  启动日志再次验证四向 rotation）：
  presenter `contract=PARTITION endpoint=te_compose` 创建成功；四向 rotation 日志
  均出现；用户确认**画面与触摸正常**。
- 固件：`buddy.bin` 2,105,184 B；`ui_apps.bin` 863,440 B；GSPB 863,376 B；
  安装包 `esp-buddy-mosaico-v1.1.1.irisfw` 1,922,310 B。
- 已知限制：四个 90° 档位；平放保持；无 gyro/磁力计；无设置开关；未加 GSP 层
  触摸门控；长时间/低电量稳定性未测。

## 依赖与许可

BMI270 驱动来自 BSP 管理的 `espressif__bmi270_sensor` 组件；`app_orientation`、
`app_display` 修改为 Apache-2.0。无新增第三方资源。
参考：ESP-Mosaico 官方 Vibe Mode 源码（`esp-mosaico-utils` 分支
`feat/vibe-nand-optimization` / `codex/vibe-combined-20261019`）与 ESP-Mosaico 用户指南。
