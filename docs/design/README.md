# ESP Buddy · 大字三页版 UI 概念（2026-12-26）

> **状态：已实现并用于 2026-12-26 的固件**。本目录保留最初的七个界面概念稿与
> HTML 源；实际 GSP 截图在 [`../screenshots/`](../screenshots/)，刷机与实机结果见
> [`../real-device-test-2026-12-26.md`](../real-device-test-2026-12-26.md)。

参考项目：[DSH 状态桌面机 · ESP-Mosaico](https://mosaico.ai/zh-hans/software/a8sCjNbUfC7L)
（IDEA 200406，同为 ESP32-S31 + 480×480 触摸屏）。它最值得借鉴的不是配色，而是：
**三页（状态 / 用量 / 连接）、字少而大、底部固定翻页、状态和用量一眼可读**。

![改版前后对比](00-before-after.png)

![总览](00-overview.png)

## 先看这两张

- [`00-before-after.png`](00-before-after.png)：同一块 480×480 屏，左边是首轮实机截图
  （`device-final.png`），右边是状态页提案。标题直接点出问题：**不是屏幕小，是字太小、信息太挤**。
- [`00-overview.png`](00-overview.png)：七个界面的联系表 + 字号变化表，适合快速比较。

## 七个界面

| 文件 | 界面 | 要点 |
|---|---|---|
| [`01-status-working.png`](01-status-working.png) | 状态（工作中） | 67px 中文状态、26px 动态消息、会话计数、最近 1 条活动；底部用量 peek + 翻页 |
| [`02-usage.png`](02-usage.png) | 用量 | 68px 累计 Token、三项计数、40px 上下文百分比与进度条 |
| [`03-connection.png`](03-connection.png) | 连接 | 57px 已连接状态、DeepSeek-Mosaico；配对 / 校时 / 传输 / 固件 |
| [`04-approval.png`](04-approval.png) | 审批（全屏） | 23px 提示正文、76px 高按钮、26px 中文按钮；保留真实提示示例 |
| [`05-pairing.png`](05-pairing.png) | 配对确认码 | 81px 六位码 `428 913`，22px 说明 |
| [`06-result-allowed.png`](06-result-allowed.png) | 审批结果 | 126px 图标环 + 45px 结果字；拒绝分支同布局，红色 ✕ / 「已拒绝」 |
| [`07-waiting.png`](07-waiting.png) | 等待连接 | 大图标 + 43px 标题 + 21px 引导 + 广播状态 |

源文件：[`mockups.html`](mockups.html)（`?screen=status|usage|connection|approval|pairing|result|waiting`）、
[`overview.html`](overview.html)、[`before-after.html`](before-after.html)。单屏 PNG 为 960×960
（480×480 布局的 2× 预览），联系表为 1.5×。

## 相比现在改了什么

| 元素 | 现在 | 提案 |
|---|---|---|
| 状态大字 | 22px、英文 `WORKING` | **67px 中文** `工作中`，颜色区分状态 |
| 动态消息 | 16px | **26px**，最多两行 |
| 指标数字 | 28px | 状态页 28px；用量页主数字 **68px** |
| 上下文 | 13px 文本 + 细条，和 Tokens 并排 | 用量页 40px 百分比 + 10px 进度条；状态页只留底部 peek |
| 审批正文 | 16px | **23px** |
| 审批按钮 | 184×50、16px 字 | 约 208×76、**26px 字** |
| 页面 | 1 页仪表盘 + 覆盖层，一屏约 10+ 项信息 | **3 页**：状态 / 用量 / 连接；每页 2–4 个重点 |
| 翻页 | 无 | 左右滑动 ↔ 底部 **42px** 箭头；到首末页不循环 |
| 语言 | 静态标签英文、动态内容中英混合 | 静态标签改中文；动态消息仍按 Host 原文 |

数字/中文的具体对比见 [`00-overview.png`](00-overview.png) 右下角「字号对比」。

## 设计结构

### 三页

- **状态页**：对应「抬头 0.5 秒能不能回答现在在干嘛」。
  `工作中 / 空闲 / 等待审批 / 已离线` → 67px 色块字；下一行是 Host 的 `message`；
  再下一行是 `4 个会话 · 1 个运行中 · 0 个待审批` 与最近一条 `entries[0]`。
  `WORKING → 工作中`（琥珀）、`IDLE → 空闲`（绿）、`STANDBY → 已离线`（灰）、
  `WAITING → 等待审批`（琥珀/强调色）。
- **用量页**：对应「还剩多少上下文、用了多少」。
  `tokens` 大数字、三项计数、`context_value / context_window` 百分比 + 进度条。
- **连接页**：对应「连上了吗、配对/校时正常吗」。
  大号 `已连接` + 设备名；四格：配对（`bonded`）、校时（`has_time`）、传输
  （`BLE NUS · Buddy v2`）、固件（当前 `Buddy 1.4.0`；概念稿最初按 1.0.0 绘制）。
- **固定页脚**：`用量 469M · 上下文 57%` + `‹ 1 / 3 ›`。三页共用，翻页不循环；
  对应参考项目的「固定页脚：token + 费用 + 页码 + 箭头」。
- **全屏覆盖层**：审批、配对确认码、审批结果、等待连接出现时覆盖三页；
  审批结束/取消后回到之前所在页（待实现时记录 `current_page`）。

### 与现有 Buddy 数据的对应

没有新增协议字段；除另注明的两项外，都来自现有 `app_buddy_state_t` / transport：

| 画面内容 | 来源 |
|---|---|
| 状态、颜色、消息 | `link`、`live`、`total/running/waiting`、`message` |
| 最近活动 | `entries[0]`；当前 4 条列表首屏只显示最近的 1 条（见「取舍」） |
| Token / 会话 / 上下文 | `tokens`、`total/running/waiting`、`context_value/window` |
| 已连接、校时 | `link == CONNECTED`、`has_time` |
| 已绑定、配对码 | transport 的 `bonded` / `has_passkey` + `passkey`（需把 `bonded` 加入状态快照，一行的改动） |
| 固件 | 项目版本 `Buddy 1.4.0`（静态；概念稿最初为 1.0.0） |
| 审批 | 现有 `prompt_tool` / `prompt_hint`；真实测试提示文本用作样例 |
| 示例数值 | 4 会话 / 1 运行中 / 0 待审批 / 469M tokens / 57% · 600K / 1.05M；与首轮实机同一量级 |

**没有照搬参考项目的「主机 IP / 费用估算 / 入出缓存明细」**：Buddy protocol v2 不带这些
数据；本设计只用 ESP Buddy 已经收到的字段（配对码 428 913 为样例）。

## 取舍（实现时采用）

1. **活动列表会变短**：从 4 条缩为 1 条。换来的是字号可放大 1.6–3 倍与一屏留白。
   没有增加第 4 页「会话」：状态页仍显示会话 / 运行中 / 待审批三个计数，活动列表
   只保留最近一条（`entries[0]`）；其余由 Host 侧保留。
2. **动态中文统一为 24px Regular**：原稿消息 26px、审批正文 23px；为了只保留一个
   全字符覆盖的大字体，实现统一用 24px（审批页/状态页仍分别按照原稿层级排版）。
   状态 67px、连接 57px、标题/结果 45px、页标题 31px、按钮 26px 使用 Source Han
   Sans SC Bold；小标签 16px Regular。全文覆盖仍为 1,938 字符 / 1,803 汉字。
3. **审批提示**：24px 自动换行，最多 5 行，超出以 `…` 省略；真实测试提示和多行演示
   提示都验证了按钮不被遮挡。
4. **中英双语**：静态标签全中文（参考项目风格）；动态消息/条目按 Host 原文。等待页
   第一行为了在 24px 下排成两行，使用「打开 DSH 的 ESP Buddy 插件」。

## 落地结果（与概念稿的差异）

- **已落地**：`tools/buddy_ui_generate.py` 生成 140 个对象的三页场景 + 设置 Drawer；`app_buddy.c`
  驱动 PageFlow（页脚箭头 + 左右滑动）、主层/全屏覆盖层、状态/用量/连接、审批、
  配对、结果与等待页；`app_buddy_ble` 把 transport 的 `bonded` 补进状态快照。
  上一轮复审的安全逻辑（tap-time prompt id、仅 live 可审批、失败重开、
  `context` 超 100% 显示真实值）全部保留。
- **背景**：浏览器稿的径向渐变最初做成设备端竖向渐变 + 两个低对比圆；用户随后要求
  “背景改成纯色”，最终实现为纯色 `#0B0F17`，移除 `bg` 渐变和两个装饰圆，也无全屏
  背景图。上面的 HTML/PNG 概念稿仍保留最初的渐变，作为设计过程记录；当前模拟器截图
  （`docs/screenshots/`）已是纯色版。
- **审批按钮**：设备版是纯中文文字大按钮（不再在按钮内画 ✓/✕ 图标）；结果页仍用
  绿色 ✓ 环 / 红色 ✕ 环。
- **字体与预算**：通过项目内 `cmake/buddy_ui_bundle.cmake` 给 GSP 编译传
  `FONT_CODEC a8_rle`（Mosaico 默认 wrapper 未透传）。v1.4.0 GSPB **884,048 B**，
  `ui_apps.bin` **884,112 B**，距 1 MiB 上限余 **164,464 B（15.7%）**。其中 24px
  常规字体 688,187 B、粗体标题合计 49,040 B、16px 小标签 12,401 B；其余为拉丁字体、
  图标与场景。完全不用 RLE 时字体 1,504,448 B（bundle 超过 1 MiB），因此 RLE 是
  该方案的构建前提。
- **连接页**：`配对 已绑定/未绑定` 来自 transport 的 `bonded`；`校时` 来自 `has_time`；
  `BLE NUS · v2` 与当前固件版本（v1.4.0 为 `Buddy 1.4.0`）为静态展示；顶栏在品牌与
  时钟之间新增电量三态（正常/充电/低电，见 `feedback-and-battery.md`）。没有 Host IP/费用字段，与原稿一致。
- **实际截图**：`docs/screenshots/dashboard.png`、`usage.png`、`connection.png`、
  `approval.png`、`approval_long.png`、`allowed.png`、`denied.png`、`pairing.png`、
  `waiting.png`、`stale_prompt.png`、`context_over.png`；它们由当前 GSP 场景的
  Host 模拟器生成，与设备构建使用同一份 `main.json` / 字体（纯色版）。`device-redesign-*.png`
  是 17:53 刷入的**渐变版**实机截图；`device-solid-connection.png` / `device-solid-final.png`
  是纯色版实机截图。v1.4.0 设置页从顶部滑出（`settings.png`、`settings-changed.png`、
  `settings-closed.png`、`settings-prompt.png`，Host 同场景）；`device-v140-status.png`
  是 v1.4.0 实机状态页，`device-v140-usage.png` 是实机用量页，`device-v140-sleep.png`
  是实机 AI 键息屏；`asleep.png`
  是 v1.3.0 起的 AI 键息屏（纯黑 + 暗提示，v1.4.0 复测含顶部下拉无效）；
  `device-v130-status.png` 是 v1.3.0 实机截图。`device-v120-status.png` /
  `device-v120-usage.png` 是 v1.2.0（电量顶栏 + 审批到达反馈）实机截图；
  `battery_low.png` / `battery_charging.png` / `battery_invalid.png` 是 Host 预览；
  `device-v111-status.png` 是 v1.1.1 状态页；`device-v110-*` 是 v1.1.0 调试记录。
- **验证**：Host **16/16** 场景（含 `pages` 箭头/滑动、`context_over` 翻页、三个电量态、
  `asleep` 息屏层、`settings` 设置抽屉与 `settings_prompt` 审批自动关设置）、
  strict GCC、`gspc diagnose` 0 诊断、`pre_commit`、固件构建均通过；17:53 的渐变版与
  18:22 的纯色版 `iris system-update` 均已成功；v1.1.1 加 BMI270 自动旋转（官方
  Vibe Mode 的 presenter 旋转 + 原始轴映射），`boot_id=14928279159882716580`、
  `app_version=1.1.1`，用户已确认官方正立下**画面和触摸都正常**。v1.2.0 加顶栏电量与
  审批到达短震+三连音，用户确认可用；v1.3.0 加 AI 键息屏/唤醒与审批到达自动亮屏；
  v1.4.0 加顶部下拉设置页（亮度 20–100、到达震动/提示音开关，自动保存）。
  详见根 README、
  [`docs/feedback-and-battery.md`](../feedback-and-battery.md)、
  [`docs/imu-auto-rotate.md`](../imu-auto-rotate.md) 与第二轮实机文档。

## 文件

```
docs/design/
  00-before-after.png     改版前后对比板
  00-overview.png         七屏联系表 + 字号表
  01-status-working.png   状态 · 工作中
  02-usage.png            用量
  03-connection.png       连接
  04-approval.png         审批
  05-pairing.png          配对确认码
  06-result-allowed.png   审批结果（允许）
  07-waiting.png          等待连接
  mockups.html            七个单屏的 HTML/CSS 源（480×480 CSS px）
  overview.html           联系表源
  before-after.html       对比板源
```

参考链接：[https://mosaico.ai/zh-hans/software/a8sCjNbUfC7L](https://mosaico.ai/zh-hans/software/a8sCjNbUfC7L)
（DSH 状态桌面机 · ESP-Mosaico，IDEA 200406，MIT）。本设计只借鉴其**三页结构、大状态字、
底部翻页、低信息密度**；视觉、图标、配色与数据映射仍属于 ESP Buddy / Mosaico Edition。
