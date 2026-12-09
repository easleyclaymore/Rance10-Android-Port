# 兰斯10 · Linux 移植 —— 会话上下文（必读）

> 工作区根 `兰斯10/AGENTS.md` 是**指向本文件的软链接**（agent harness 注入用），
> 不是副本；唯一正文在仓库内这一份（版本控制、门禁 `gen-doc-numbers.py --check`
> 的判据）。这里**不写状态**——卡点与现状的唯一来源是 `docs/STATUS.md`。

## 0. 核心目标（唯一目标，压缩上下文后仍然成立）

**把《ランス10》在 GNU/Linux 上原生跑通、直到通关。**

不是"研究 AIN 字节码"、不是"修渲染 bug"——那些都是手段。
本仓库 = 引擎（`src/` 解释器 + HLL 绑定 + parts 引擎），游戏数据在
工作区的 `Rance10_Port/game/`（不随仓库分发）。

**工作方式是给 xsystem4 这个 C 解释器补齐缺失的字节码语义与 HLL 绑定**，
不改游戏、不改 `.ain`。所有改动都要换来"AIN 能多往下走一段"，否则不做。

## 1. 每次会话开场，先读这三份（不要凭记忆）

| 文件 | 读它要得到什么 |
|---|---|
| `docs/STATUS.md` | 现状 / 当前最大卡点 / 必读契约 / 纪律 |
| `docs/TECH_DEBT.md` | 未结债（决定下一步做什么） |
| `docs/HYPOTHESES.md` | 假设台账（别重复验证已被证伪的东西） |

**单一信息源**：状态只在上表三份里定义，其余文档只能链接、不得复制。
历史全文在 `archive/`（只读）。本文件**不是**状态文档。

## 2. 卡点：**不要**从本文件读状态

唯一的卡点定义在 `docs/STATUS.md` §0「最大卡点」。本文件若写一份拷贝，
它一定会过期，而照着过期的卡点干活是项目已经吃过的大亏（D264–D269）。

## 3. 纪律（违反会污染整局判断）

- 跑测默认独立 Xvfb（`:90+`，`tools/run/run-headless.sh`，自带 3G 上限）；2026-12-09 用户已口头授权可使用 VM 真实桌面观察跑测。真实桌面必须 `XSYS4_REAL_DISPLAY=1` + `XSYS4_FULLSCREEN=1`，截图必须用 `XSYS4_SHOT_DIR` + `engineshot`（不要用 import/x11grab 抓 GL 窗口）。
- 判据用日志：`[inp] EndInput clicked=N` 的**部件号**、`[calltotal]`、
  `grep -c "act] loaded"`、`ERROR=0`；不看"我点了几次"。
  不要主动抓帧截图（截图对 AIN 语义与 HLL 补全基本无作用）。
- 限流探针的"没有输出"≠"没有发生"（债 `[PROBE-GATED]`）。
- 部件号可跨活动复用、AIN 运行时会改父 → 任何"按部件号跨行取数"的结论
  都要同时核 `activity` 与 `par=`。
- **文档只写结论**，过程进 `archive/`。改代码/文档后跑：
  `python3 tools/gen-doc-numbers.py --check`（含 `gen-switches.py --check`）
  与 `check_core_deps.py`，非 PASS 即失败。
- 重构完成 = 编译通过 + `check_core_deps.py` PASS + 端到端跑一次。

## 4. 压缩上下文后的恢复动作

若你（模型）发现自己不知道项目在做什么、或不确定当前卡点：
**立刻重读 `docs/STATUS.md` §0，不要猜、不要从旧记忆推。**
