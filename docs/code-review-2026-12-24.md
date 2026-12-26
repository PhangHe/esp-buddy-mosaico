# 代码复审记录 — 2026-12-24

> 说明：本记录针对 2026-12-24 的旧版单页 UI 构建与代码；其中的 9 场景/构建哈希是当时
> 状态。2026-12-26 已换成大字三页版并重新刷机（新增 `pages` 场景，现为 10 场景）；
> 本记录里的 prompt 绑定、live 门控、失败重开、context 超窗等安全逻辑均保留。当前状态见
> [`real-device-test-2026-12-26.md`](real-device-test-2026-12-26.md) 与根 README。

首轮实机验证后做的独立逻辑复审（两份只读审查 + 主代理逐行检查），覆盖
`app_buddy` 状态机、`app_buddy_ble`/`main` 生命周期与并发、Host 演示状态机、GSP
回调语义和文档约定。下面只列可复现或可定位的逻辑问题及处理结果。

## 已修复

| 级别 | 问题 | 处理 |
|---|---|---|
| 高 | **点击绑定到「当前」而不是「被点击」的审批。** `show_result_now` 只记 decision；下一次 apply 若 Host 已把 prompt 换成 B，`take_action()` 会返回 A 的 decision + B 的 id；Host 清空或断线时返回空 id，点击静默丢失。 | 新增 `pending_prompt_id`，在按钮事件时快照 id；`take_action()` 返回该快照。apply 在 prompt 清除/换 id/断线/变为 stale 时丢弃未处理动作，绝不回复另一个 prompt。见 `app_buddy.c`、`app_buddy.h`。 |
| 高 | **stale prompt 仍可点击。** `has_state` 为真但 `live=false`（30 s 无状态）时仍显示审批页；core 会拒绝 `!live` 的回覆，UI 却显示成功并一直隐藏同一 prompt。 | `has_prompt` 现在同时要求 `state->live`；stale 时隐藏审批，恢复 live 后重新显示该 prompt。新增 `stale_prompt` 场景覆盖。 |
| 高/中 | **回覆失败不可见。** `prompt_approve_once/deny` 只确认入队；立即失败只写日志，core 之后以 `ERROR_ACTION` 丢弃动作也不反映到 UI。 | 新增 `app_buddy_reopen_prompt()`（校验 id 后仅重开该 prompt）与 core `ERROR_ACTION` 事件监听；立即入队失败或 core 拒收后下一次 apply 重新显示审批供重试。发送无传输层 ACK 的限制仍保留。 |
| 中 | **prompt 文本/工具/id 读取非原子。** 每次 getter 单独解锁；Host 换 prompt 时可能拿到 A 的 id + B 的 hint。 | 读 tool/hint 后再读一次 prompt id，不一致则丢弃本次 prompt 等下一 tick；不改第三方 core。 |
| 中 | **context 超窗口时被悄悄截断。** used 先被 clamp 到 window，文本变成 `100% · 200K / 200K`。 | 文本使用真实 `context_value`（可显示 >100%，如 `125% · 250K / 200K`）；仅进度条 clamp 到 0–100。新增 `context_over` 场景。 |
| 中 | **Host 演示 passkey 溢出。** round ≥417 后 passkey >999999，控制器拒绝显示配对码却显示“查看配对码”。 | `next_passkey` 改为 `428913 + (round*1371)%500000`，每轮均为六位数；配对无有效 code 时 waiting 文案改为 “Starting pairing / Preparing the Bluetooth passcode...”。 |
| 中 | **Host 断线时未退休 prompt。** 断线会重放同 id/index；上一轮决策残留；最后 100 ms 的点击被静默消费。 | 断线时活跃 prompt 递增 serial、清除决策痕迹；`enter_connected`/新 prompt 激活清 `have_decision`；过期 action 显式记录丢弃。 |
| 中 | **清理失败路径 UAF。** timer 创建失败时忽略 transport/core delete 的返回值就释放 `link`/mutex；若 delete 失败，core 之后可能仍回调已释放 context。 | 仅当 transport 与 core 均确认删除成功才释放 `link`/mutex；否则保留 context 并记录错误，避免悬空回调。 |
| 中/低 | **Kconfig 最大长度与缓存不一致。** prompt id 最多 128 字节（缓存仅 127）；message/entry 最多 256 字节（缓存 255/127），超出时 dedup 失效或截断命中导致不更新。 | 缓存按 Kconfig 最大范围 +1：message/entry 257，prompt id 129；README/头文件写明上限。 |
| 低 | **entry 有 count 但全为 NULL/空时** 不显示任何行也不显示占位。 | `empty` 改为 `shown_count == 0`。 |
| 低 | 文档说点击后 id 在「下一次 apply」前有效（实际会被覆盖）；`prompt_hint_truncated` 的说明过度；`README` 说 task stack 低；安全配对写成 SC-only。 | 由 tap-time 快照修复 id 生命周期；订正文档（见下）。 |

修正 `app_buddy.h` 的公开约定：`action.prompt_id` 来自点击时快照，在下一次 accepted
action 或 destroy 前有效；`message`/`entry` 上限 256 字节、prompt id 128 字节、
tool 64 字节、hint 1024 字节（与 Buddy core 默认 Kconfig 一致）。

## 文档订正：栈指标不是系统最小栈

复审确认 `device-status.task_stack_free_min_bytes` **只**是 ESP-Iris worker 的
`uxTaskGetStackHighWaterMark2(NULL)`（`esp_iris.c`），该任务栈大小
`CONFIG_ESP_IRIS_TASK_STACK_SIZE=3328`；实测 1,592–1,752 B 空闲约剩一半，不是“最低
任务栈”或 GSP/Buddy/NimBLE 的余量。此前把它列为低栈风险是误读，已在
[`real-device-test.md`](real-device-test.md) 和 README 更正；`iris memory` 两次失败，
所以 GSP 渲染任务/Buddy core/NimBLE host 的独立高水位仍未测得。

## 未在本次修改（保留为后续工作）

1. **整包快照非原子**：已做 prompt id 二次校验，但 message/entries/tool 仍可能在一个
   100 ms tick 内短暂拼接旧/新值；要彻底解决需要第三方 core 提供单锁的 atomic
   snapshot API。
2. **render-task 上的轮询/互斥/日志**：GSP timer 回调运行在 render task；`link_tick`
   会做最多约 10 次 core getter（`portMAX_DELAY`）以及少量日志。未发现死锁或实机故障
   证据，但这是架构风险；更稳妥是专用应用任务轮询 core → 双缓冲最新快照 → timer
   只做 `app_buddy_apply`。可能与 Iris USB 超时有关，但尚无证据，未作为修复宣称。
3. **初始 apply 在 app_main 中**（而非 timer/render task）：main 栈 20 KB，实测安全；
   首次点击窗口前按钮处于隐藏态。仍建议用 prepared-start 回调或 timer-first。
4. **第三方 BLE transport 的健壮性**：忽略 `nimble_port_freertos_init` 错误、
   `nimble_port_stop` 失败未清 `delete_in_progress`。属于 `third_party/` 上游代码，
   未在原样复制件中修改。
5. **`app_buddy_destroy()` 无 `esp_gsp_flush()`**：Host 模拟器在静默后销毁；设备从不
   销毁。文档已要求 quiesce，若以后需要热销毁需补同步。
6. **Iris USB 间歇超时**：仍待查（Gateway/USB/调度均可能）；Iris worker 栈不是低栈。
7. **Host 测试缺口**：新增了 stale_prompt/context_over 场景；但自动断言仍不检查
   label 文本、drop/重放、passkey 极值和拒绝重试路径，后续可加 controller 级单测。

## 修复后的验证

- `python tests/run_sim_scenarios.py`：**9/9 PASS**（原 7 个 + `stale_prompt` +
  `context_over`）。
- 回归截图：`docs/screenshots/review-stale-prompt.png`（STANDBY、审批隐藏）与
  `docs/screenshots/review-context-over.png`（`125% · 250K / 200K`、进度条封顶）。
- Host 两个 C 源文件 `gcc -std=c11 -Wall -Wextra -Werror -fsyntax-only` 通过。
- `idf.py -D IDF_TARGET=esp32s31 build`：`BUDDY_BUILD_EXIT=0`，`app_buddy.c` 与
  `app_buddy_ble.c` 重新编译；仅保留既有的 `vibe_mode` 分区尺寸提示。
- 修复版 `build/buddy.bin`：2,050,592 字节，SHA-256
  `2F3EC03C…B7ED463`。`build/ui_apps.bin` 仍为 715,024 字节（UI 场景未变）。
- **本轮没有重新刷写设备**；设备上仍是首轮实机验证的构建（`buddy.bin` 2,050,720 字节，
  SHA-256 `AD46B79C…9099ACC9`）。要让修复生效，需要用户同意后再运行
  `mosaico.py iris system-update --project projects/buddy`。
