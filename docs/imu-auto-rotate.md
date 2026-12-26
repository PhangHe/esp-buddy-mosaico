# IMU 自动旋转（v1.1.0，2026-12-26）

ESP Buddy 用板载 **Bosch BMI270（I2C0 `0x69`，共享中断 GPIO2）** 做四向屏幕
自动旋转：把设备立着/倾斜转到 0°、90°、180°、270° 时，画面与触摸方向一起跟随；
平放在桌面时用陀螺仪 Z 轴跟踪水平转动；快速摇晃会被当作 motion 冻结，不会误转屏。

代码位于 [`components/app_orientation`](../components/app_orientation/README.md)，
显示事务在 `app_display_rotate()`，主任务负责串行化。

## 行为

| 摆放 | 判定 | 结果 |
|---|---|---|
| 正立或倾斜（XY 平面重力 ≥ 0.50 g） | 加速度计给出绝对角度 `theta`（设备顺时针偏离正立的角度） | 稳定 700 ms 后切到最近 90° 档 |
| 平放桌面（XY 重力不足） | 读取陀螺仪 Z 轴积分（`theta -= gz·dt`），0° 为开机/上次正立角度 | 转动后等 700 ms 静止再切档 |
| 摇晃 / 快速甩动（线性加速度 > 0.45 g 或 > 500 dps） | 冻结 `theta`、清候选计时、保持原方向 | 不会因为晃动而转屏 |
| 斜放（接近 45° 边界） | 最近象限；候选需连续 700 ms 静止 | 避免在边界来回翻 |
| 平放开机 | 当前平放姿态作为 0° 参考；之后陀螺仪跟踪转动 | 不会在无法判定方向时乱转 |

- 只在静止状态（线性加速度 ≤ 0.17 g、陀螺 ≤ 15 dps）计时；放置过程中不转。
- 采样 50 Hz；`bmi270` 使用 BSP 默认 ±4 g / ±2000 dps、100 Hz ODR。
- 转屏不会重置 Buddy 状态：当前页面、审批层、BLE 连接都保持。只有面板 MADCTL
  和 CST9220 触摸变换改变。
- 无设置开关；不读取磁力计，不做连续自由角度旋转，只做 4 个 90° 方向。

## 硬件轴与方向校准

BSP / ESP-Mosaico-Claw 记录 BMI270 相对屏幕 **顺时针安装 90°**。设备任务把传感器
坐标换成显示坐标（屏幕右 = +sensor Y，屏幕上 = −sensor X，屏幕法线 = +sensor Z）：

```
display accel = (sensor ay, -sensor ax, sensor az)
display gyro  = (sensor gy, -sensor gx,  sensor gz)
```

- 正立正常摆放：显示坐标加速度 ≈ `(0, +1, 0) g`，`theta = atan2(-ax, ay)`；实测
  v1.2 初始日志 `accel=(-0.10, 0.99, 0.02)`，`theta≈6°`，轴映射与方向一致。
- 设备顺时针转 90°：实测日志 `accel=(-1.00, 0.01, 0.06)`，`theta≈90°`，判定正确。
- 平放：实测加速度 ≈ `(0, 0, +1) g`；陀螺仪 Z 轴正值为逆时针，故 `theta` 按
  `theta -= gz·dt` 积分（屏幕上方为 +Z，面朝观察者）。

### 方向映射的第一次实测反馈

首次 v1.1.0 测试构建（2026-12-26 傍晚）把“设备顺时针 90°”映射为
`BSP_DISPLAY_ROTATE_270`。日志确认实际执行了：

```
app_orientation: orientation settled: device=90 deg CW -> display=270 deg
S31-Mosaico-LCD: CO5300 rotation set to 270 (touch synchronized)
mosaico_buddy: screen rotated to 270 deg
```

用户实机反馈：**画面转了但不对；标题跑到右侧，需要顺时针歪头看**
（即画面相对世界顺时针歪 90°）。据此把映射改为

```
display rotation = device clockwise angle      // 90° CW 设备 -> BSP 90
```

并重建/刷入 `v1.1.0`（`app_version=1.1.0`、`boot_id=15031094739402044375`）。
**该修正后的方向尚未完成第二次实机确认**：用户先结束了本轮手动测试。日志确认
新固件启动后 `theta≈6°`、未触发旋转（设备已放回正立），IMU 任务/版本/界面数据都
正常；下次把设备转到 90° 时可确认标题是否正立。如果仍不对，只需修改
`app_orientation.c` 的 `display_rotation_for_device_cw()` 这一个映射常量。

> 排查/测试时注意：Iris 截图捕获的是 GSP 逻辑像素缓冲（BSP README 也说明
> “Iris captures the pixel buffer before the panel transfer”），所以截图永远
> 是正立的逻辑画面，**不能用来判断物理旋转方向**；需看实际面板 + 日志。
> 测试时数据线曾被转动带脱，导致 USB/COM 消失；重插并开机后日志正常，不是固件崩溃。

## 软件结构

- `components/app_orientation/app_orientation_logic.c`：纯 C 估算器，无 ESP-IDF 依赖；
  输入显示坐标 accel/gyro + 时间，输出新的 0/90/180/270 顺时针角。包含低通/重力
  校正、平放陀螺积分、静止计时、象限稳定性、摇晃冻结。
- `components/app_orientation/app_orientation.c`：初始化/启动 BMI270、4 KiB/优先级 3
  任务、50 Hz 读取、坐标变换、日志与单槽目标队列。
- `main/main.c`：启动 `app_orientation_start()` 后，主任务成为显示生命周期任务；
  取队列目标 → `app_display_rotate()`（最多 3 次重试）。
- `components/app_display/app_display.c`：`esp_gsp_esp_lcd_pause()` →
  `bsp_display_set_rotation()`（CO5300 MADCTL + CST9220 触摸）→
  `esp_gsp_esp_lcd_resume_paused()` → `esp_gsp_flush()`；避免 MADCTL 改动与 GSP
  flush/TE 竞态。若暂停返回带 token 的错误会尝试 resume，避免丢 UI。
- 任务栈 4096 B；主任务循环保持 `app_main` 存活；没有新增定时器/ISR。

## 验证

- `python tests/run_orientation_logic.py`：**34 checks, 0 failures**，覆盖：
  0/90/180/270 正立切换、平放陀螺仪顺/逆时针转、22.5° 部分转动保持、
  摇晃不转屏、65°/25° 边界选择。
- `python tests/run_sim_scenarios.py`：**10/10 PASS**（UI 场景未变）。
- `gspc diagnose main.json`：0 条诊断；`idf.py build` → `BUDDY_BUILD_EXIT=0`
  （app 2,130,336 B；GSPB 863,696 B；`ui_apps.bin` 863,760 B）。
- 实机日志（首次方向测试）：连续多次 `device=90 deg CW -> display=270 deg` 与
  `device=0 -> display=0`，`CO5300 rotation set` 均成功；GSP pause/resume 无错误；
  BLE 数据继续刷新；无 panic/重启。**方向问题见上；修正版待再次目视确认。**
- 如要把映射常量改成 180° 偏移或改变陀螺仪符号，只需改
  `display_rotation_for_device_cw()` / `theta` 积分符号，并用逻辑测试回归。

## 依赖与许可

BMI270 驱动来自 BSP 管理的 `espressif__bmi270_sensor` 组件（Apache-2.0），
ESP-Mosaico-BSP 的 `bsp_imu_*` 接口；新增应用代码 Apache-2.0。
参考：ESP-Mosaico 用户指南（v1.2 引脚/I2C 表）、ESP-Mosaico-Claw
`mosaic_imu_platform.c`（BMI270 90° 顺时针安装说明）。无新增第三方资源。
