# xsystem4 · Rance10 原生移植（SDL2 时代归档）

让《ランス10》在 Linux / Android 上**原生**运行，不走 proot / 转译层。
引擎骨架源自 AliceSoft System4 的开源类 Unix 实现（C + SDL2 + OpenGL，GPL-2.0）。
Rance10 用 **AIN v12** 字节码，在值表示、接口派发、泛型容器、存档格式上都有
上游未覆盖的语义，这些由本项目用反汇编与存档文件逐条取证补齐。

> **本仓库记录的是 SDL2 时代的移植过程，只读归档。**
> 当前主线仓库是同级的 [`xsystem4-sdl3/`](../xsystem4-sdl3)（SDL3 后端）。

> **本仓库不维护项目状态。**
> 现状 / 阶段 / 卡点 / 必读契约的**唯一信息源**是
> [`xsystem4-sdl3/docs/STATUS.md`](../xsystem4-sdl3/docs/STATUS.md)；
> 未结技术债与已清零索引在
> [`xsystem4-sdl3/docs/TECH_DEBT.md`](../xsystem4-sdl3/docs/TECH_DEBT.md)。
> 两份都在主线仓库的 git 里（有版本控制），本文件不复述、只给链接。
> 开关数 / HLL 覆盖率 / 基线 KPI 等数字以主线仓库的 `docs/STATS.md` 为准（脚本生成，禁止手写）。

## 获取源码

`libsys4` 是 submodule，remote 指向上游（我们无推送权限）：必须递归拉取，
再把 `patches/*.patch` 应用到工作树。**绝不用 gitlink 记一个别人拉不到的本地提交。**

```sh
git clone --recurse-submodules https://github.com/easleyclaymore/Rance10-Android-Port.git
git -C subprojects/libsys4 apply ../../patches/0001-libsys4-gsave-v8.patch
git -C subprojects/libsys4 apply ../../patches/0002-libsys4-ajp-metrics.patch
```

补丁内容：gsave v8 / 泛型数组、AJP metrics。已应用过会提示 `already applied`，忽略即可。

## 构建

依赖（Debian/Ubuntu 包名）：`meson` `ninja-build`、`libsdl2-dev`、`libglew-dev`、
`libfreetype-dev`、`libpng-dev` `libwebp-dev` `libturbojpeg0-dev`、`libsndfile-dev`、
`libffi-dev` `zlib1g-dev` `libdeflate-dev`、`bison` `flex`、`libcglm-dev`（可缺省，
meson 自动拉取）、chibi-scheme（可选调试器）。完整清单见 `meson.build`，
本机备忘见 `tools/env/inst-deps.sh`。

```bash
mkdir build && meson build && ninja -C build
```

> **踩坑**：桌面环境里 `PYTHONHOME` / `PYTHONPATH` 指向别的 Python 时，meson 会死在
> `ModuleNotFoundError: encodings`。构建前把变量摘掉：
> `env -u PYTHONPATH -u PYTHONHOME -u PYTHONDONTWRITEBYTECODE ninja -C build`

## 运行与跑测

```bash
build/src/xsystem4 /path/to/game_directory     # 或进入游戏目录后直接执行
```

跑测**只走** `tools/run/run-headless.sh`（独立 Xvfb + 3G 内存上限）。
命令、动作序列语法、跑测配方、日志前缀契约、诊断开关的总入口见
**[`docs/SDK.md`](docs/SDK.md)**；离线工具（不启动游戏、不需要 X）的参数与模式细节见
**[`docs/OFFLINE.md`](docs/OFFLINE.md)**；`tools/` 目录分层见 `tools/MAP.md`。

## 门禁与分支

```sh
python3 tools/check_core_deps.py    # Core Layer 无 Linux-only 头 / 硬编码路径 + 文档数字校验
```

Core Layer = `vm.c` / `page.c` / `heap.c` / `ffi.c` / `pal.c` 及对应头文件；平台服务经
`include/pal.h` 注入，Linux 实现在 `src/pal_linux.c`，Android 阶段提供 JNI 实现。

| 分支 | 用途 |
|---|---|
| `main` | 远端交付基线（单提交，历史已扁平化） |
| `public-baseline` | 单提交基线指针 |
| `rance10-native` | 完整移植历史（只读，SDL2 时代） |
| `upstream` | 历史遗留的上游快照（只读，不再同步） |

分支只描述归档结构；**日常开发在 `xsystem4-sdl3/`**，不在本仓库。

## 内容边界

| 路径 | 内容 | 入库 |
|---|---|---|
| `src/`, `include/`, `meson.build` | VM / 渲染 / HLL 源码 | 是 |
| `subprojects/libsys4` | 上游 submodule（gitlink） | 是 |
| `tools/`, `patches/` | 离线工具、构建/跑测脚本、门禁、子模块补丁 | 是 |
| `docs/` | 方法论 / 工具链 / 台账 / 生成物 | 是 |
| `build/`, `game/`, `logs/` | 编译产物、游戏本体（有版权）、跑测日志 | 否 |

## 文档地图（四层信息架构，每类信息只有一个源）

> ① 入口＝会话必读（**状态在主线仓库 `xsystem4-sdl3/` 的 git 内**）｜② 工作流＝攻当前卡点｜③ 知识＝查字典｜④ 生成＝脚本维护。
> 完整分层见 [`xsystem4-sdl3/docs/STATUS.md`](../xsystem4-sdl3/docs/STATUS.md) §6。

| 层 | 想知道 | 唯一源 |
|---|---|---|
| ① 入口 | 现状 / 阶段 / 卡点 / 必读契约 / 纪律 | [`xsystem4-sdl3/docs/STATUS.md`](../xsystem4-sdl3/docs/STATUS.md)（主线仓库 git 内） |
| ① 入口 | 未结技术债 / 已清零索引 | [`xsystem4-sdl3/docs/TECH_DEBT.md`](../xsystem4-sdl3/docs/TECH_DEBT.md)（主线仓库 git 内） |
| ① 入口 | 仓库定位 / 构建 / 门禁 / 分支 | 本文件（**不写状态**） |
| ② 工作流 | 假设台账 / 变更影响面清单 | `docs/HYPOTHESES.md` / `docs/IMPACT.md` |
| ② 工作流 | **第一章 121 个 HLL 的 L2/L3 达标计划与台账** | `docs/HLL-L3.md`（台账块由 `hll_hotness.py --emit` 生成） |
| ③ 知识 | 工具链入口 / 动作序列 / 跑测配方 / 日志前缀 | `docs/SDK.md` |
| ③ 知识 | 渲染后端决策（含 SDL2→SDL3 迁移评估） | `docs/RENDER-BACKEND.md` |
| ③ 知识 | 离线工具参数与模式 / HLL 全量普查方法 | `docs/OFFLINE.md` |
| ③ 知识 | 引擎移植方法论（对外成书） | `docs/GUIDE/` |
| ③ 知识 | `tools/` 目录分层 | `tools/MAP.md` |
| ③ 知识 | 工程管理复盘（**面向管理者，AI 会话不读**） | `docs/PROJECT-MANAGEMENT.md` |
| ③ 知识 | 官方手册索引 / 图片陷阱 / 验收判据 | `docs/MANUAL-INDEX.md` |
| ③ 附件 | 上游自带英文兼容性表（与本项目无关，不纳管） | `game_compatibility.md`（本仓库根） |
| ④ 生成 | 官方手册全文 md + 随附图片（禁止手改） | `docs/MANUAL/` |
| ④ 生成 | 诊断开关总表 / 项目数字（禁止手写） | `docs/SWITCHES.md` / `docs/STATS.md` |
| 历史 | 全文 / 取证链 / 阶段性清单（含 `HLL-GAP.md`） | `../archive/`（只读） |

> **单一信息源规则**：任何当前状态、数字、契约、配置**只在上表对应的那一份里定义**；
> 其它文档需要引用时只能写链接或一句指针，不得复制一份会过期的副本。

## 来源与许可

- 引擎骨架来源：[nunuhara/xsystem4](https://github.com/nunuhara/xsystem4)（GPL-2.0）。
  **本仓库已独立演进**：不跟进上游提交、不向上游推送，`subprojects/libsys4` 的改动
  以 `patches/*.patch` 形式记录在本仓库内（见下）。
- 许可：**GPL-2.0**（见 `COPYING`）。本项目同样以 GPL-2.0 发布。
- 游戏本体、图像、音频等素材版权归 AliceSoft，**不包含在本仓库内**。
