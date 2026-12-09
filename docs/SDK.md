# xsystem4 移植工具链（SDK 参考）

> 这份文档回答「我要做 X，该用哪条命令」，是 **`xsys4` 入口命令与跑测链的唯一定义处**。
> 离线工具的参数 / 模式只在 [`OFFLINE.md`](OFFLINE.md) 定义（本文只给路由，不列参数）；
> 开关总表看 `SWITCHES.md`、项目数字看 `STATS.md`（均由脚本生成）；
> 项目状态 / 卡点看 `docs/STATUS.md`。
> 方法论在 `docs/GUIDE/`，**不要往这份文档里写踩坑经过或当前状态**。

## 这是什么

一套用于**黑盒字节码引擎的逆向移植**工具链：从 `.ain` 反汇编、到运行时诊断、
到无头自动化跑测。厂商没有提供 SDK，这些工具是逆向出来的，所以每一条
能力都对应"当初为了回答某个问题才造它"。

**它不是什么**：不是游戏 mod 工具，不修改 `.ain` 内容，不含游戏资源。

## 三层结构

| 层 | 工具 | 特点 | 何时用 |
|---|---|---|---|
| 离线分析 | `ain_at` `ain_audit` `ain_xref` `exdump` `gsave_dump` | 不启动游戏、不需要 X、秒级 | 读代码、查符号、对签名（详见 [`OFFLINE.md`](OFFLINE.md)） |
| 运行时 | `build/src/xsystem4` + `XSYS4_*` 开关 | 需要 X（或 Xvfb）、能看真实状态 | 查"跑起来为什么不对" |
| 自动化 | `run-headless.sh` + `RANCE10_LIVE_SEQ` | Xvfb 里跑、出日志和截图 | 回归验证、复现点击流程 |

## 五分钟上手

```bash
cd Rance10_Port/xsystem4

./tools/xsys4 doctor            # 环境是否齐（引擎 / 数据 / Xvfb / xdotool）
./tools/xsys4 build             # 构建引擎
./tools/xsys4 build tools       # 构建离线工具（ain_at 等）

./tools/xsys4 sym FindEmptyIndex          # 它叫什么号、多大
./tools/xsys4 disas Party@FindEmptyIndex  # 它长什么样

./tools/xsys4 run first 100 /tmp/first.png
ls /tmp/first_*_wait.png                   # 每一步都会截图
```

跑测日志在 `Rance10_Port/logs/live_<tag>.log`。

## 配置：动作序列

`xsys4 seq` 的第二个参数是一个用分号分隔的小语言。坐标是 **1920×1080 下的绝对坐标**
（脚本内部按窗口缩放换算）。

| 动作 | 语义 | 备注 |
|---|---|---|
| `wait:3000` | 等 3000 **毫秒** | 注意单位是毫秒，不是秒 |
| `click:135,576` | 左键点 | 每步之后自动截图 |
| `rclick:135,576` | 右键点 | |
| `move:135,576` | 移动鼠标 | |
| `key:Return` | 按键 | X11 keysym |
| `until:SceneParty:20000` | 等到日志出现该字符串 | 默认超时 60 秒；等到后再多等 1.5 秒 |
| `clickunless:135,576:SceneParty` | **日志里没有该字符串时才点** | 命中率低时的重试链 |

**鼠标点击前必须先用 `key:Shift_L` 激活窗口**（`[D242]`，`s24/s26/s27` 对照实测）。
Xvfb 没有 WM，`click()` 内部的 `windowfocus` 不够：同配方下 `click:960,540` 的
`[inp]` 一直是 `clicking=0`，而且 `XSYS4_MOUSE_DBG=1` 的 `[mouse]` 探针
**一条都没有** —— SDL 根本没收到 `SDL_MOUSEBUTTONDOWN`（不是引擎丢边沿）。
前面加一步 `key:Shift_L` 后立刻变成
`clicking=1 → down=900000716 → EndInput (clicked=900000716)`。
`engineshot` 的 `alt+s` **不能**代替它（带 Alt 修饰，SDL 侧不认）。

```bash
# 战斗中「点开始 → 点技能」的稳健写法
RANCE10_LIVE_SEQ="wait:25000;key:Shift_L;wait:1000;click:960,540;wait:6000;\
key:Shift_L;wait:1000;click:650,683;wait:8000"
```

`clickunless` 是这套语言里最有用的一步。标题画面的「开始」按钮出画时刻
受贴图加载影响，固定 `wait` + 单次点击的实测命中率只有约 30%；改成
"没进就再点一次"能把这个数拉到接近 100%，而一次跑测要两分钟，值得。

**点击的「按下保持时长」也是配方的组成部分**（`[D245]`）。`click()` 里
`mousedown` 与 `mouseup` 之间原本 `sleep 0.12`，而 llvmpipe 下实测只有
13.5 fps（74ms/帧），120ms 只覆盖约 1.5 帧——按下态落在帧边界上时整帧
采样不到，40 次点击只有 9 次产生 `[inp] EndInput`。已改为 `sleep 0.2`
（≈3 帧）。判据始终是「有几次 `EndInput`」，不是「我点了多少次」。

## 跑到第一章剧情（真实流程，2026-11-18 复核）

```sh
RANCE10_LIVE_SEQ="wait:20000;click:646,738;wait:6000;click:960,540;wait:4000;\
until:MessageWindow02:20000" \
  xsystem4-sdl3/tools/run/run-headless.sh ch1 120 /tmp/ch1.png
```

- `click:646,738` = 标题「从头开始」/ Chapter1（EX 声明坐标，与 `STATUS` 坐标表同源）。
  **旧版本这里写「已失效」是错的**：2026-11-18 用 `h2/h3/h4/b4` 多次复现都能进。
- 若先弹出「网络确认」对话，先 `click:963,817` 再点标题。
- `until:MessageWindow02` 命中即表示第一章 ADV 已装载。

另一条路（跳过剧情直达地图）：

```sh
XSYS4_AUTO_MAP=1 \
RANCE10_LIVE_SEQ="wait:26000;key:Shift_L;wait:600;click:995,373;wait:6000;\
key:Shift_L;wait:500;click:853,471;wait:8000" \
  xsystem4-sdl3/tools/run/run-headless.sh ch1 78 /tmp/ch1.png
```

- `click:995,373` → ハルマン区域（装载 `SceneQuestMap`/`QuestMapFrame`/`QuestInformationPanel`）
- `click:853,471` → ランク・バル主城节点 → `MessageWindow02` 装载、地图暗化 `a=127`

> `AUTO_MAP` 会跳过背景层初始化，**不能**用它判断背景是否正确；验背景必须走真实流程。

三次点击前都要 `key:Shift_L`（`[D242]`）。标题画面那一步不要指望固定坐标。

## 渲染后端：默认 Xvfb 是软件，硬件要显式开

`run-headless.sh` 默认起独立 Xvfb，而 **Xvfb 没有 DRI3/GLX 硬件**，于是 Mesa
回落到 `llvmpipe`。`run-live.sh` 早年还额外写死了
`LIBGL_ALWAYS_SOFTWARE=1` + `GALLIUM_DRIVER=llvmpipe`（D249 已改为默认不设，
`XSYS4_FORCE_SOFTWARE_GL=1` 可回退）。

实测对照（`XSYS4_GL_DBG=1` 打印 `[gl] vendor/renderer`）：

| 跑测方式 | renderer | fps |
|---|---|---|
| 默认（Xvfb） | `llvmpipe (LLVM 23.1.4, 256 bits)` | **13.5** |
| `XSYS4_REAL_DISPLAY=1` + 真实桌面 | `Mesa Intel(R) Graphics (ADL-N)` | **99.7** |

```bash
# 走硬件：复用本机桌面（会弹窗口、xdotool 会动真实鼠标）
DISPLAY=:1 RANCE10_LIVE_ALLOW_DESKTOP=1 XSYS4_REAL_DISPLAY=1 \
  XSYS4_GL_DBG=1 XSYS4_FPS_DBG=1 \
  xsystem4-sdl3/tools/run/run-headless.sh tag 60 /tmp/tag.png
```

两道闸必须同时满足：`XSYS4_REAL_DISPLAY=1`（跳 Xvfb）+
`RANCE10_LIVE_ALLOW_DESKTOP=1`（放行非 `:9x` 的 DISPLAY）。
**性能类结论（帧率、演出时长、点击命中率）一律注明用的是哪个后端** ——
13.5 与 99.7 差 7 倍，混着比会得出完全不同的结论。

> **2026-11-16 用户明确要求：跑测不要占用他的显示器。**
>
> **2026-12-09 用户口头授权：后续跑测可直接占用真实桌面（DISPLAY=:0），但必须带 `XSYS4_FULLSCREEN=1`；截图必须用 `XSYS4_SHOT_DIR` + `engineshot`，不要用 `import`/`x11grab` 抓 GL 窗口。**
> `XSYS4_REAL_DISPLAY=1` 从此是**禁用状态**，只在用户当次口头授权时才能开。
> 默认一律走 Xvfb（`:90+`，隔离、不弹窗、不动真实鼠标）。
> 代价是 llvmpipe 13.5fps；需要性能数据时向用户申请，不要自己决定。

```bash
# 从标题到任务地图，稳健版
./tools/xsys4 seq map1 \
  "clickunless:634,734:SceneQuestMap;wait:3000;clickunless:300,300:SceneQuestMap;until:SceneQuestMap:40000" \
  110
```

**序列点击必须落在游戏进程存活期内。** 旧版 `run-live.sh` 在序列之前有固定
前置流程（等网络确认、OK 重试、右键推进标题 9 次、每步 ffmpeg 截图），实测
会把第一次 `click` 推到跑测第 85 秒；SECS 给 55/90 时点击落在 timeout 之后，
X 树变 `0 children`、`xdotool` 报 `window:1135`（root）——这**不是** SDL 窗口
消失，是游戏已被 kill（D181 用每秒 `xwininfo -root -children` 采样证实窗口
一直存在到跑测结束）。

D182 已砍掉前置耗时：`AUTO_MAP` 时跳过无效的右键循环，序列逐步截图默认
关闭（要逐帧对照设 `RANCE10_STEP_SHOT=1`）。现在用 `until:<场景名>` 代替
固定 `wait`，**SECS=55 即可**跑完编队两击。
判据：开 `XSYS4_CLICK_DBG=1`，每一次 `CLICK` 行都必须是
`ptr=... window:2097204`（游戏窗口）且 `xwininfo` 为 `2 children`。
`SHOT` 会在序列结束后补拍一次，避免拍到场景切换的 clear color。

**等场景要等到「子视图」就绪。** 编队界面用 `until:Game/Party/SceneParty` 太早——
那一刻 `OrganizationCardView` 还没装载，卡片列表是空的，`GetCardId` 返回空串，
点击会被 `OnClickCard` 提前 return（D179 的症状换个形态复现）。要等
`until:Game/Party/OrganizationCardView` 再 `wait:4000`，两击闭环才稳定。

## 配方

### 标题菜单（ゲームスタート UI）按钮全图

标题 8 个按钮全部委托 `SceneTitle@OnClickMenu`(23448)：**先 `Result::set(实参)`，
再按实参 SWITCH 336 分发**；boot 主环 (22576) 拿 RunTitle 的返回值 SWITCH 316：
**case 0→Chapter1、3→Chapter2、4→Chapter3，其它值回标题循环**。

| 按钮 id | TitleMenu::String | 语义 | OnClickMenu case 行为 | 坐标(1920x1080) |
|---|---|---|---|---|
| 0 | Chapter1 | **开始第一章** | RunClearPoint(0)（可用时）→Close | (548,718) 红球 |
| 1 | Load | 读档 | FadeOut→RunLoad | (756,718) 红球 |
| 2 | CardList | 卡片一览 | FadeOut→RunCardList | (758,963) 金框 |
| 3 | Chapter2 | 开始第二章 | RunClearPoint(1)（可用时）→Close | (964,718) 红球 |
| 4 | Chapter3 | 开始第三章 | 只 Close | (1172,718) 金框? |
| 5 | Yakata | 屋敷 | FadeOut→RunYakata | (1178,963) 金框 |
| 6 | Menu | 菜单/设置 | RunCommonMenu(0) | (10,982) 金框+NEW标 |
| 7 | Enquite | 问卷/通信 | RunNetworkConfirmation | (968,963) 金框 |

- `TitleMenu::String`(36014) 是条目类型→字符串的映射表；`Parse`(36015)
  解析定义串；`OnClickMenu` 的 SWITCH **按条目类型分发**（0-7 全表见上）。
- **开始游戏的按钮 = id0 红球，点击 (646,738)**——冒烟跑的固定点击点就是它，
  Chapter1 全流程（ClearPoint 选择屏→任务地图）由它打通。
- 按钮美术 = TextButton 子件的 PARTS_FLAT（200x200 红球 / 194x92 金框，
  全部 loaded=1）；label 是名字叫 "Text" 的 PARTS_TEXT 子件。
- **结构（D498 定）**：每个按钮 = UC TextButton 宿主（196x40 命中框 + label，
  `pos` 是命中框左上角，按钮中心 = 框中心）→ 容器 → 预览 flat(200x200)
  + 预览 text。**预览件不按自己的 pos 摆**：flat 画布以命中框中心对齐，
  内建占位圆盘让位（`XSYS4_TITLE_UI_FIX=0` 回退）。
- **已知缺陷**：id2/3/4 三个按钮不渲染（flat 全在、容器 ButtonBase1/2
  已淡入，卡在按钮自身 SetAlpha 动画任务未推进——缺失集合 z=23..38 连续段）；
  按钮 label 渲染成点线（文本内容本身是点，SetText 未被标题路径调用的证据
  成立，真 label 来源待考古）。

### 打开游戏内设置菜单（CommonMenu / コンフィグ）

标题菜单 8 个按钮全部委托到 `SceneTitle@OnClickMenu`(23448)，按按钮 id 经
SWITCH 336 分发：**case 6 → `Scenes::RunCommonMenu`**，对应按钮 id=6、
父命中盒 `(10,982,196,40)` —— 点击坐标 **(108,1002)**。

```bash
RANCE10_LIVE_SEQ="wait:2000;click:108,1002;wait:12000" \
    ENGINE_BIN="$PWD/build-sdl3/src/xsystem4" tools/run/run-headless.sh cfgmenu 100
grep 'CommonMenu' ../logs/live_cfgmenu.log
```

验收判据（d497b_cfg/cfg2 实测）：`Game/CommonMenu/CommonMenu`(29 parts) +
`MenuContext` 装载、0 ERROR；`AFBGMMode.asd`/`AFCGMode.asd`/`GameConfig.asd`
写出。注意两点：
- **菜单场景是模态的，不能 AUTO_CALL 冷调**——`SceneCommonMenu@Run`
  在无场景栈状态下会卡死自己的等待环，把启动流饿死（d497b_menu 实测
  loaded=0）；
- CommonMenu 装载后**没有再触发 dump**——`XSYS4_DUMP_BTN` 只在点击
  派发时扫（vm.c:2922），且只列 TextButton；CommonMenu 的复选框是
  CheckBox 部件（D174 旁路表族），不在清单里。交互深度考古待续。

### 设置菜单里的交互（现状 D498）

菜单是**两栏**：左栏 8 个导航项（加载/ALTC/快进/剧情回顾/场景回顾/消除对话框/
更换/存档）+「返回」+「あらすじモード」复选框；右栏 6 项（关闭游戏/回到标题界面/
收集/指南/设置/重新战斗）+ Help。屏上坐标由 `[parts]` 快照给：
`Game/CommonMenu/CommonMenu` 的 `900000098..106` 是左栏（196x40，x=0），
`900000113..121` 是右栏（196x40，x=1296），`900000108` 是复选框（60x60）。

- **左栏可用**：AIN 自己的 `WaitForClick`+`EndInput` 轮询，点「加载」(150,173)
  右栏就切到存档列表界面（`自动SAVEデータ` / `任意SAVEデータ` / `关闭`）。
- **右栏仍点不动**：菜单项是 `MenuContext`/`ActivityButton`（GUIEngine 的 AIN
  组件），不是 `Parts`/`TextButton`，引擎侧又没有「部件号→FunctionSet」绑定，
  所以 `[pev]` 恒「候选 0」。见 `[MENU-CLICK]`。
- **两个已修的坑**：① `pe_click_reent` 布尔被菜单的 `WaitForClick` 长循环卡死，
  菜单内所有点击都派发不出去（现为深度计数）；② 点「设置」(1394,828) 会先被
  512x91 的高亮底板 CG 抢走，现按「装饰 CG 让位到 uc 宿主」处理。
- 截图配方（**必须用引擎自截图**，X11 抓屏在 GL 直绘下常空）：
  `XSYS4_SHOT_DIR=/tmp/x ... SEQ="wait:5000;click:108,1002;wait:9000;engineshot;wait:2000"`

### 我要知道「这个函数到底有没有被调用」

### 我要知道「这个函数到底有没有被调用」

```bash
XSYS4_CALL_TRACE=24317,24300 ./tools/xsys4 seq probe1 "..." 110
grep '\[call\]' ../logs/live_probe1.log
```

输出 `[call] #n 函数名 (fno) ret=返回地址 csp=调用点`。
统计次数：

```bash
for f in 24317 24300; do echo "$f=$(grep -ac "($f)" ../logs/live_probe1.log)"; done
```

**判据**：0 次不等于"没跑"，见下面「诊断输出的契约」里关于探针限流的警告。

### 我要知道「某个变量此刻是什么值」

在判定点下断点，不要猜返回值：

```bash
# 442eb2 是 FindEmptyIndex 里 LT 指令的地址
./tools/xsys4 dump 442eb2,4 ise1 110     # verb 自己会设 XSYS4_DUMP_AT
```

输出帧名、`this` 每个成员、局部变量、操作数栈、以及 AIN 调用栈。

字符串成员会连文本一起打（`-> str ""`）—— 判断"空串还是 null"时这是决定性的。

### 我要知道「这个地址属于谁」

```bash
./tools/xsys4 at 0x3750d4 6        # 从任意地址反汇编（可未对齐）
./tools/xsys4 disas QuestMapObjectLoader@Init   # 对整个函数
./tools/xsys4 sym CheckNoLeader    # 按子串找
```

> `at:` / `fno:` / `findsym:` 等参数与模式见 [OFFLINE.md](OFFLINE.md)；这里只给入口命令。

### 我要知道「部件为什么不显示」

```bash
XSYS4_PARTS_DUMP=1 XSYS4_CTRL_DBG=1 ./tools/xsys4 seq p1 "..." 110
grep '\[parts\]' ../logs/live_p1.log | tail -20
grep '\[ctrl\]'  ../logs/live_p1.log | tail -5
```

一行里带全了判断所需的一切：

```
[parts] <活动名> no=900000458 ctrl=4 z=35 pos=(0,507) 512x91 a=255 ps=0 st=1 tex=1 uc=-
```

`a`=alpha、`ps`=当前状态、`st`=内容类型（1=CG 2=TEXT 9=FLAT）、`tex`=纹理是否存在。
五种"显示了却看不见"的成因各有对应字段，逐个排除比猜架构快（见 GUIDE 4.7）。

### 我要复现一个点击流程

```bash
XSYS4_INPUT_DBG=1 ./tools/xsys4 seq c1 "wait:16000;click:135,576" 100
grep 'click=1' ../logs/live_c1.log | head
```

`[inp]` 会列出点击位置的候选部件（`hb` 命中盒、`global` 绝对坐标、`click/pass/show`）。
**先证明点击落在了目标上，再讨论功能对不对。**

#### 进/出「部队编成」的真实路径（D191，无需任何后门）

```bash
XSYS4_AUTO_MAP=1 XSYS4_CALL_TRACE=26394,24290,24301,29658 \
./tools/xsys4 seq party "
  until:SceneQuestMap:30000; wait:6000;
  click:1819,1002; until:Game/Party/OrganizationCardView:30000; wait:6000;
  rclick:960,540; wait:12000" 80
```

| 动作 | 坐标 | 命中 |
|---|---|---|
| 进编队 | `1819,1002`（地图右下 `TextButton` 中心） | `Scenes::RunParty(26394)` |
| 出编队 | 任意位置**右键** | `SceneParty@OnRClick(24290)` → `Close(24301)` → `SceneStack@Exit(29658)` |

三条容易踩的：

1. **「戻る／決定」是右键，不是界面按钮**。屏幕上 (1542,782) 那个空按钮是
   `PartyModeButton`（模式切换），`[inp]` 里 `ck=0`，点了不会有业务动作。
2. **右键靠消息第三变量区分**：AIN `CallDelegateMouseClick` 用 KeyCode 选
   delegate 列表（1→this[7]、2→this[8]、4→this[9]），
   `AFL_Parts_AddWholeMouseRClickEvent` 注册的是 index 8。所以右键不是新消息
   类型，而是同一个 `PARTS_MSG_MOUSE_CLICK_AIN` + `VK_RBUTTON`。
3. **别用 `XSYS4_AUTO_RUNPARTY` 验退出**：它从帧泵里重入 `vm_call(26394)`，
   会和 AIN 自己的 `AddLayer/Join` 叠层，退出后图层残留、画面变黑——那是后门
   的锅，不是引擎的。验进出闭环必须走真实点击。

### 我要复现某次历史跑测

**环境变量是复现条件的一部分**，漏一个数值就会对不上，而且看起来像回归。
兰斯10 常用的几个：

| 变量 | 作用 | 漏了会怎样 |
|---|---|---|
| `XSYS4_AUTO_MAP=1` | 自动推进到任务地图（后门） | acts 从 49 掉到 35，还多一个 `IsCheckBoxChecked` ERROR |
| `XSYS4_PARTS_DUMP=1` | 部件快照 | 只是少日志，不改行为 |
| `XSYS4_CALL_TRACE=<fno,…>` | 调用追踪 | 只是少日志 |
| `RANCE10_LIVE_SEQ` | 动作序列（`seq` 已处理） | — |
| `RANCE10_STEP_SHOT=1` | 自动推进路径下也保留每步截图 | 不设只影响诊断产物，不改游戏行为 |

实测教训：复现 D167 的菜单测试时漏了 `XSYS4_AUTO_MAP=1`，得到
`35 acts / err=1`，与历史的 `49 acts / err=1` 不符，一度怀疑是工具目录
调整引入的回归。补上后逐项吻合（连 `MenuContext` 的 5985 行都一样）。

**判据**：复现的对照项要具体到数字（acts 数、日志行数、最后一个活动的名字），
不要只比"看起来一样"。

### 我要验证「这次修改没破坏基线」

```bash
./tools/xsys4 check                     # 门禁 + 开关标注
./tools/xsys4 seq base1 "<已知能跑通的序列>" 110
```

基线判据（以任务地图为例）：`0 ERROR`、活动数稳定、关键 `[call]` 命中数稳定。
三个数任何一个变了，先解释清楚再继续。

### 我要一次性扫多个场景（场景矩阵）

单条序列只能证明「这一步没坏」。要看「哪些场景变了」，用矩阵：

```bash
./tools/xsys4 matrix m1            # 扫节点 1,2,3,4
./tools/xsys4 matrix m1 1,2,5       # 指定节点
MATRIX_SECS=100 ./tools/xsys4 matrix m1 1,2

# 与上一份矩阵对比
 diff ../logs/matrix_a.txt ../logs/matrix_b.txt
```

每个节点一行，列是**可机器比较**的：`rc / err / core / df / oob / acts / unimpl / black / scenes`。
`black` 是末帧非黑像素百分比（引擎自截图，不是 X11 抓屏）；`scenes` 列出该节点走到的 `Game/*` 活动。

矩阵会**清掉所有 `XSYS4_*`**，每个节点用独立存档目录 —— 否则格与格不可比。
节点靠 `XSYS4_NODE_DIGIT` 换 `KeyBase` 末位，其余配方完全相同，
所以**唯一变量就是那个数字**。

> 实测（`m3`）：节点 1 → 24 个活动、末帧 95.8% 有内容；
> 节点 2/3 → 73 个活动、61.6% —— 后者走进了战斗，前者没有。
> 这正是矩阵要回答的问题：「我以为都验过了」到底验了哪几个。

### 我要决定「先补哪个没实现的 HLL」

**别按缺口字母顺序补。** 启动期 544 条 `Unimplemented`，实测运行期
热缺口 **0 个** —— 它们全在还没走到的模块里。

```bash
XSYS4_HLL_HOT=1 ./tools/xsys4 run hot1 60 /tmp/hot1.png
./tools/xsys4 hot ../logs/live_hot1.log
./tools/xsys4 hot ../logs/live_hot1.log --gaps   # 只看热缺口
```

输出按「跑过的场景里实际调了多少次」倒序，分四档：

| 档 | 含义 | 该干什么 |
|---|---|---|
| `hot` | 被调用但**没有** C 实现 | 立刻补 —— 这些是静默失败点 |
| `live` | 已实现且在跑 | — |
| `warm` | 已实现但本次没走到 | 别优化 |
| `cold` | 没实现也没调用 | 冻结，等对应模块开工 |

「有没有实现」不靠猜：启动期会为**每个**未实现导出打一行
`Unimplemented library function:`，那个集合就是缺口集合，与热力表取交集。

### 我要加一个新开关

1. 代码里 `getenv("XSYS4_XXX")`，默认关闭
2. 在 `tools/switch-desc.txt` 加一行（名字 `TAB` 一句话用途）
3. `./tools/xsys4 check` —— 它会重新生成 `docs/SWITCHES.md`

没写说明也能跑，但 `SWITCHES.md` 里会显示 `—`，且 `check` 的返回值会带着这个数。

### 两个使用边界

**`xsys4 switches <词>` 是整行 grep**，不是只匹配开关名。查 `CTRL` 会连
描述里含 "controller" 的条目一起出来。想要精确，用完整名字。

**`xsys4 debt` 读的是项目根的 `TECH_DEBT.md`**，它在 git 仓库之外。
clone 仓库的人只有引擎和工具，`debt` 会报"找不到"。同理 `xsys4 check`
里的"未标注开关数"依赖仓库内的 `tools/switch-desc.txt`（这个在）。

## 诊断输出的契约

**日志前缀就是这套系统的 API**，脚本（含 GUIDE 里的所有判据）都依赖它。
改格式等于破坏兼容，新增字段只能往后加。

| 前缀 | 含义 | 谁打的 |
|---|---|---|
| `[call]` | AIN 函数调用/返回 | `XSYS4_CALL_TRACE` |
| `[hll]` | HLL 调用 | `XSYS4_HLL_TRACE` |
| `[dump]` | 断点快照 | `XSYS4_DUMP_AT` |
| `[parts]` | 部件快照 | `XSYS4_PARTS_DUMP` |
| `[ctrl]` | controller 栈 / 视觉地板 | `XSYS4_CTRL_DBG` |
| `[inp]` | 输入命中候选 | `XSYS4_INPUT_DBG` |
| `[act]` | 活动装载 | 常驻 |
| `[ARR]` | 数组操作 | `XSYS4_ARR_DBG` |
| `[stub]` | 软桩命中 | `XSYS4_SOFT_STUB` / `XSYS4_STUB_LOG` |

### 三条纪律

**一、探针限流会骗人。** 带"前 N 次"或"每 N 次"闸门的打印，
**没有输出 ≠ 没有发生**。判断某功能是否坏，必须至少有第二个独立证据
（截图 / 外部工具 / 返回值）。

**二、开关默认全关。** 交付前 `./tools/xsys4 check` 必须 PASS；
常驻诊断只用默认关闭的 `XSYS4_*`，临时探针用完删掉。

**三、不要裸跑。** 不要手写 `timeout ... xvfb-run ... > logs/*.log`：
曾因 `xvfb-run` fork 的引擎成为孤儿进程、继续写数小时，产生 124 GB 日志。
统一走 `tools/xsys4 seq` / `run-headless.sh`（自带 Xvfb 与内存上限）。

**四、缺口不等于待办。** 启动期的 `Unimplemented library function` 是**静态**
清单（544 条），绝大多数永远不会执行 —— 实测跑完第一章 + 战斗第一回合，
运行期热缺口是 **0**。看到「HLL 覆盖率 73%」不要以为差的是 27% 工作量，
真正该问的是「跑过的场景里有没有被调用但没实现的」（`xsys4 hot`）。
按缺口清单补实现，会大比例花在死代码上。

## 目录职责

工作区结构（**状态文档在仓库外**，这是最容易踩的一点）：

```
兰斯10/
├── README.md            状态唯一源（现状 / 阶段 / 卡点 / 契约 / 纪律）
├── TECH_DEBT.md         未结债唯一源
├── archive/             历史全文与取证链（只读）
└── Rance10_Port/
    ├── game/  logs/     游戏数据 / 跑测日志（均不入库）
    └── xsystem4/        本仓库
        ├── README.md    仓库元信息 + 构建 + 文档地图（不写状态）
        ├── tools/       入口 `xsys4`；内部分层见 `tools/MAP.md`
        ├── docs/        SDK / OFFLINE / GUIDE / 台账 / 生成物
        └── src/         引擎源码
```

**文档分工与体积纪律以`docs/STATUS.md` §5–§6 的文档地图为准** ——
本文不复述「只维护几处」，避免制度描述出现第二个版本。历史全文与取证链进
`../archive/`，只读。

## 还没做到的

诚实记录，避免下一个人重复踩：

- `SWITCHES.md` 里仍有开关缺用途说明；**数量以 `docs/STATS.md` 的「未标注开关」为准**，`./tools/xsys4 check` 会报这个数
- 12 个跑测脚本里还有 6 个是历史遗留（`safe_run*` `storm` 等），职责与
  `run-headless.sh` 重叠，尚未合并
- 动作序列不支持"读屏决策"（例如"看到红色才点"），只能靠 `until` / `clickunless`
- 离线工具之间没有共享的符号解析缓存，每次都重新读 `.ain`（约 0.3 秒，可接受）
