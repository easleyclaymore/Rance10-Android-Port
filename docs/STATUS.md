# 兰斯10 · Linux 移植

把 System4 / AIN v12 的《ランス10》跑在 GNU/Linux 上。核心工作不是改游戏，而是补齐
`xsystem4` 这个 C 解释器缺失的**字节码语义**与 **HLL 绑定**。
代码 `Rance10_Port/xsystem4-sdl3/`，游戏数据 `Rance10_Port/game/`。

---

## 0. 现在在哪（每次会话先读这一屏）

| | |
|---|---|
| **阶段** | **D576 定性：缺名/缺件 = 归档键编码问题。** `afa`/`flat` 的条目名在库里一直是**原始 GBK 字节**（`afa_read_entry` 走 `make_string` 直拷），而 AIN 侧名字早被转成 UTF-8，于是所有非 ASCII 名字（`シス／卡牌／星` 等）系统性查不到、ASCII 名字照常命中 —— 这就是「只有非 ASCII 失败」的真因，不是数据集缺资源。D576 给 AFA 打开路径接 `afa_open_conv(..., conv_archive_name)`（内部 `sjis2utf`，跟随 `--encoding gbk`）；D576b 启动时按文件名规律自动挂载 `CG2~CG5`、`Flat2~Flat3`；D576c 在 `construction.c` 加「GBK 字节→UTF-8 + 半角假名→全角」多候选解析，并把命中的写法写回操作节点（`cg_resolve_name`） |
| **最大卡点** | **`[BATTLE-FULL-RUN]` `[AP-SPHERE-MISS]` `[SCENE-OVERLAY]` `[TAG-TEXT]`** ① 缺名/缺件已清零：r54–r58 实测 `Invalid CG name` **0 条**（原 141）、`にパーツが見つかりません` **0 条**（原 40+），卡片/按钮/菜单贴图开始正常绘制；② 新的缺件点 `Game/Battle/Ap/BattleApSphere:0`（AP 球活动）在 r58 出现，`GetActivityPartsNumber`=0；③ 画面出现「标题页按钮 + 战斗 HUD」同屏叠加（`第二部/挑战模式/爱丽丝宅邸` 与 `前进/GAMEOVER/战斗开始`），场景切换与清理没走完；④ parts 文本里的 `[r,g,b]` 标签仍原样输出（parts 文本不走 `gfx_render_text`，剥离改动已回退） |
| **次级卡点** | `[WAITFORCLICK]`（D551 已证「多栈实例错位」是探针假象，`obj==this`），降为观察项；D553 的派发深度上限已从硬编码 4 改成可调（默认 64） |
| **本轮做过的** | **D576（r49–r58，真桌面真全屏）**：r49 验证 PACT 名字修好后 `にパーツ` 由 40+ → 0；r50/r52 探针证明 `シス／卡牌／星`(id=621)、`シス／数字／幅１６／黄`(id=1900) 等确实在归档里；r54 归一化后 `Invalid CG name` 141 → 0，同时暴露 `build_draw_cut_cg` 断言崩溃；r55 把解析结果写回节点后断言消失、贴图出图；r58 最终二进制 `6dc7071a74196bd5a7a7ffa6762da1f0`：5 回合跑测 `Invalid CG`=0、`にパーツ`=0，但出现 `BattleApSphere:0` 缺件，退出时偶发 `corrupted size vs. prev_size`。推掉的旧线：`activity.c` 的 `_talk` 后缀回退（0 触发、已回退）、`text.c` 的色标剥离（parts 路径无效、已回退） |
| **判据** | 画面一律用引擎自截图（`XSYS4_SHOT_DIR` + Alt+S，且 alt+s 前空 ≥1.5s，否则会丢帧）；层/归属看 `[ctrl] SetActive id=N -> idx=M` 与 `[ctrl] layer … parts:` 清单；HLL 进展看 `python3 tools/offline/hll_hotness.py --todo ../logs/live_<tag>.log` 的输出是否为 0 |

> **卡点必须挂债标签**：§0「最大卡点」里的 `` `[TAG]` `` 必须**逐字存在**于
> `docs/TECH_DEBT.md` 的未结区（A/B/C 组），否则 `gen-doc-numbers.py --check` 报 STALE。
> 这条是为了治「卡点过期」这类误判——状态文档声称卡在 X，而 X 早已在台账里清零，
> 于是后续会话照着过期的卡点白跑几轮（D264–D269 就是这么发生的）。
> 卡点换方向时，**先改台账再改这一行**，别只改这里。

基线四数**以 §4 生成块与 `docs/STATS.md` 为准**（禁止手写）；D214 默认零开关跑测与 D207 逐项一致、无回归。`check_core_deps.py` PASS。

编队「戻る／決定」是**右键**（不是空按钮 `PartyModeButton`）；`Party._Leaders` 是 7 元素数组（D166），改内容不改槽号。本文件只放**结论**：过程在 `archive/`，方法论在 `docs/GUIDE/`。

---

## 1. 快速开始

```sh
cd Rance10_Port/xsystem4-sdl3
tools/env/build.sh                 # 构建唯一入口（依赖预检 + 补丁 + meson + ninja）
python3 tools/check_core_deps.py      # 必须 RESULT: PASS
```

构建脚本已内置 `PYTHON*` 环境隔离（不摘时 meson 会死在 `ModuleNotFoundError: encodings`）。

### 在真桌面上跑（要真全屏时用这条）

```sh
cd Rance10_Port/xsystem4-sdl3
tools/xfs/build.sh                      # 一次性：编译 tools/bin/xfs（EWMH 全屏小工具）
export DISPLAY=:0 XAUTHORITY=/run/user/1000/.mutter-Xwaylandauth.XUS7Z3
export SDL_VIDEODRIVER=x11 EGL_PLATFORM=x11 LIBGL_ALWAYS_SOFTWARE=0 SDL_VIDEO_X11_FORCE_EGL=1
export XSYS4_FULLSCREEN=1 XSYS4_DATA_DIR=$PWD
cd ../game && ../xsystem4-sdl3/build/src/xsystem4 --nodebug --encoding gbk --save-folder /tmp/sd . &
WID=$(xwininfo -root -tree | awk 'tolower($0) ~ /xsystem4/{print $1; exit}')
../xsystem4-sdl3/tools/bin/xfs "$WID" on   # 真全屏：盖住 GNOME 顶栏，坐标 1:1
```

引擎自报 `drawable=1920x1043` 是**没进真全屏**（桌面工作区在压它）；发完 EWMH 后窗口应为 `1920x1080 @0,0`。

**跑测只有一条入口**（不许在真实桌面跑）：

```sh
cd Rance10_Port
# <tag> <秒> <截图路径>
RANCE10_LIVE_SEQ="wait:16000;click:1819,1002;wait:7000" \
  xsystem4-sdl3/tools/run/run-headless.sh tag 85 /tmp/tag.png
# 直接进第一章地图（跳过点标题）
XSYS4_AUTO_MAP=1 xsystem4-sdl3/tools/run/run-headless.sh map 60 /tmp/map.png
```

`run-headless.sh` 自起独立 Xvfb（`:90..:120`）+ `MemoryMax=3G`；`run-live.sh` 拒绝在真实桌面运行。

**坐标（视图坐标，脚本自动按窗口实际几何换算）**：

| 位置 | 坐标 |
|---|---|
| 网络确认 OK / 标题 Chapter1 | `963,817` / **`646,738`**（EX 声明坐标；D207 的 `100,60` 是布局盒被错误 VERTICAL 重排后的产物，D214 已修，见 `docs/HYPOTHESES.md` H018/D214） |
| 地图右下「部队编制」 | `1819,1002`（部件 1721,982，196×40） |
| 对话框推进 / 关闭 | `960,540` / `300,300` |
| 战斗「战斗开始」（中央红钮，部件 `900001011` 274x274） | `960,540` |
| 战斗「回合结束」（部件 `900000690` 158x78） | `1828,1025` |
| 战斗「防御」（部件 `900000692`） | `1836,889` |
| 選択肢按钮（D193 实测） | `1600,450`（部件 `900000308`，`428×170`，`global=(1438,362)`） |
| 回想/图鉴对话框两个按钮（**D382 按实机截图重测**） | 「前往一览」中心 `830,907`｜「過後查看」中心 **`1117,907`**（各 196×40）。旧记的 `984,880`/`1077,895` 都偏左，点上去等于没点 —— 判据：点完这个框必须消失，否则后面的剧情全卡在它后面 |
| 左下角棕色空按钮 = **MENU**（D382） | `112,1006`。点开是「加载/快进/剧情回顾/存档/Collection/Manual/设置/重新战斗/返回」；它在地图、任务、ADV 各屏都在同一位置 |

**官方操作（`game/Manual/r01.html` 按键表，图 `img/rm01.gif`）**：Enter/↓ 下一段文本、
**按住 Ctrl 强制快进（不论是否已读）**、`A` AUTO、`S` SKIP、Esc 设置、Home/PageUp 回顾、
右键关对话框。SKIP 只跳已读，首次跑剧情必须用 Ctrl。

Ctrl 快进是长剧情跑测唯一实用入口：`０２／ＳＴＡＲＴ`(32194) 只有 **53 条 MSG**
（128960–129012；旧记「221 条」是把后续函数一起数了，D214 纠正）。按住 Ctrl
60 秒可跑完开场剧情并走到回想对话框；逐点推进需十几分钟。

```sh
RANCE10_CLICK_SLEEP=0.3 XSYS4_AUTO_MAP=1 \
  RANCE10_LIVE_SEQ="wait:15000;keydown:Control_L;wait:60000;keyup:Control_L" \
  xsystem4-sdl3/tools/run/run-headless.sh ctrlskip 100 /tmp/ctrlskip.png
```

`keydown:`/`keyup:` 必须成对（AIN 用 `key_is_down(VK_CONTROL)` 检测按住状态，短促 `key:` 无效）；
`RANCE10_CLICK_SLEEP` 控制这两个动作的停顿（默认 1.2 不变）。

序列语法：`wait:<ms>` `click:<x,y>` `rclick:<x,y>` `move:<x,y>` `key:<keysym>` `keydown:<keysym>` `keyup:<keysym>` `until:<日志子串>:<超时ms>` `clickunless:<x,y>:<日志子串>`。
**别用固定 sleep 等场景切换**，用 `until:`。

**离线工具**（只读 AIN/存档，优先用它们，不必起游戏）：

```sh
cd Rance10_Port
Rance10_Port/xsystem4-sdl3/tools/bin/ain_at game/Rance10.ain findsym:Chapter1@Run   # 函数号/地址
Rance10_Port/xsystem4-sdl3/tools/bin/ain_at game/Rance10.ain fno:23612              # 反汇编 + 局部变量
Rance10_Port/xsystem4-sdl3/tools/bin/ain_at game/Rance10.ain atf:0x375098           # 地址属于谁
tools/bin/ain_xref game/Rance10.ain call 23595           # 谁调了它
tools/bin/gsave_dump logs/savedir/<tag>/GlobalSave.asd   # 存档能否读回
Rance10_Port/xsystem4-sdl3/tools/offline/alice.sh ain dump --function "X@Y" -o f.x game/Rance10.ain   # 带符号反汇编
Rance10_Port/xsystem4-sdl3/tools/offline/alice.sh ex dump -o x.x /tmp/a.pactex                        # EX 全字段
```

`tools/offline/alice.sh` 是外部 alice-tools 的包装（自动补中文版必需的
`--input-encoding gbk --output-encoding utf-8`）；分工见 `docs/OFFLINE.md`。

**两套现成夹具**（都在 `Rance10_Port/game/`）：

- `全CG周目继承存档/rance10/*.asd` —— PC 原版通关档（gsave **v8**）。
  用法：`cp -a` 到 `logs/savedir/<tag>/` 后加 `XSYS4_SAVE_GROUP_ANY=1`；
  判据 `gsave_dump` 报 `OK`（359 全局 / 349 数组 / 12813 记录）。
- `CE数据表/Rance10.CT` —— 原版 cheat 表，14 条构成一块 15 项 int32 战斗参数区。
  **裸地址是 Windows 进程快照，不能用于本 VM**；要做 cheat 得改 AIN 全局或离线编辑 `.asd`。


---

## 2. 现状

**「现在卡在哪」只有一处定义：§0。** 本节只列**已经打通的能力**，不写状态结论
（历史上这里写过一份「无已知卡点」，与 §0 的 `[TURNSTALL]` 直接打架 —— 第二份状态
就是过期源头的典型）。

已打通：启动链 / 活动子系统 / 场景栈 / 帧循环、标题界面（D131/D141）、第一章任务地图、
任务信息面板（D142/D143/D149）、部队编成完整渲染（D177）、存档 gsave 写读 + 原版 v8 读入、
剧情 ADV（D214–D217）、VS 对阵与战斗 UI（D224）、
**从标题一路点击/快进走到 `Game/Battle`，全程无后门（D386）**、
回合开始的 `SceneTurnStart` 演出能走完（D389）。

未打通的部分、当前卡点与判据见 §0 与 `TECH_DEBT.md`。

---

## 3. 必读契约（改 VM 前）

按"错一处炸一片"排序。只写规则与后果，取证在 `docs/GUIDE/`。

1. **`AIN_IFACE(89)` 占两槽** `[object, vtable offset]`，object 在低槽；`nr_args` 只数逻辑参数。
   弹参/填参/栈重排必须按槽数走 `function_argument_slots()`（见 27/28）。
2. **`AIN_WRAP(82)` 的 `postset` 例外**：声明 `vars=[WRAP, VOID, 临时…]、nr_args=2`，
   这个 2 已含 WRAP 第二槽。**跳过 void 时必须同时 `args++`**，否则多吃一槽、弹掉
   `[obj,fno]`，`this` 变成栈上残留值。判据：`XSYS4_MC_SLOT_DBG` 里 `nargs != slots`。
3. **泛型 `array` 由首个元素定型**（`array_settle_type()`）。默认成 `AIN_ARRAY_INT` 会让
   字符串元素不参与引用计数，`DELETE` 后留悬空槽号。
4. **HLL 返回槽宽由 CALLHLL 第三立即数决定**，不是声明类型；未解析到元素也要压同样多槽。
5. **HLL 按名字绑定**（`link_static_library`），不是按位置；同名重载（`Array.First/Any`）
   是否带谓词要查**被调函数声明**。
6. **组件类型号以游戏自身 EX 为准**：`0=按钮 8=布局BOX 15=用户组件 17=CG 19=文本
   26=flat 28=动画`。照抄 upstream 会得到 SpinBox。
7. **flat v≥15** 的图形键是 `graphic.frames[f].keys[i]`（每 SWF 图层一个）；v<15 才是
   `count + keys[]`。只写 v<15 → 全部 UI 不画。
8. **编码**：游戏是 GBK；`.pactex` 条目名是 GBK 字节；flat 变体用**全角 `／`**。
9. **0 号 heap 槽是保留 GLOBAL_PAGE**（`PUSHGLOBALPAGE` 压字面量 0）。页类型
   `GLOBAL=0 LOCAL=1 STRUCT=2 ARRAY=3 DELEGATE=4 IFACE=5`。
10. **`DELEGATE_PAGE` 每 3 槽一条 `[obj, fun, seq]`**，有效性 = `heap_get_seq(obj)==seq`；
    只能走 `delegate_append/clear`，不能自造结构。
11. **v12 版本分派坑**：`S_MOD` / `OBJSWAP` / `DG_STR_TO_METHOD`（v≥11 带立即数）/
    `SR_ASSIGN`（数组元素三值形式）。
12. **动画时钟是帧心跳的一部分**：`flat/animation/flash` 的帧号只在
    `parts_advance_animation()` 里推进；纯 AIN 自旋时不推进 → "有部件、无变化"。
13. **纯 AIN 等待循环必须由帧心跳驱动**：`WaitForClick` 自旋回不到 `sact_Update()`，
    既无 `handle_events()` 也无 `scene_render()`。`vm_frame_pump()`（每 4096 指令，
    `XSYS4_NO_PUMP=1` 关）解决；命中测试与菜单消息另需 `PE_PumpInput()`。
14. **`SceneStack@Join`(29656) 是「每点一次刷新一帧」的循环**：
    `init; loop { if (IsFinish()) break; Ｐ＿点击実行(0); }`，而 `Ｐ＿点击実行`(7659)
    通体只有 `return parts::detail::WaitForClick()`，后者每轮做一次 `AFL_View_Update`。
    所以一段 N 帧的演出要 N 次**有效**点击才播完（"点在不在"不影响）。
    判据必须用 `[call] 29658`(Exit) / `[inp] EndInput` 的计数，不是"我点了几次"。
15. **帧率先看渲染后端，再看管线**：headless 走 Xvfb（无 DRI3）→ `llvmpipe`；
    `XSYS4_REAL_DISPLAY=1` + 真实桌面 → `Mesa Intel(R) Graphics`。
    实测同场景 **13.5 fps vs 99.7 fps**（7 倍）。`XSYS4_GL_DBG=1` 打 `[gl] renderer`。
    性能类结论（帧率/演出时长/点击命中率）必须注明后端，否则两次测量互相矛盾。
16. **`Array.Alloc(n)` 对结构体数组必须构造出 n 个元素**（含构造函数）。否则元素是 0，
    读 vtable 直接越界。
17. **`VM_ERROR` 是 `_Noreturn`**：写在它之后的探针会被当死代码删掉。探针放前面，或改
    `WARNING` + `return`。
18. **字形纹理（单通道 rmap）必须展开成 RGBA 再上传**：`GL_R8/GL_RED` 会让按 vec4 采样的
    着色器读到 `rgb=0,a=1`（文字整块黑或透明）。
19. **文字走精灵路径**（`gfx_render_texture`），不要走 `parts_render_texture`
    （对字形纹理一个像素都不出，见 `[UC-TEXSHADER]`）。
20. **`SetComponentShow` 的编号可能是部件号也可能是图层号**：部件号 ≥ `1000001000`，
    图层号是小下标 → `<100000000` 一律按图层处理。
21. **遮挡不要写成"压栈即盖住下层"**（会一弹对话框就整片黑）。规则是"视觉地板"：某层
    出现过铺满视图且不透明的部件就算地板，比它低的层不画，且**认定后记住**。
22. **用户组件的 EX `数据` 必须原样写回引擎**（`PE_SetUserComponentData`）。不写回则
    `GetUserComponentData(no,"参数")` 恒 `(nil)`，`TextButton@Init` 在"参数≥2"处直接
    return，整条点击链断在最上游。
23. **死掉的字符串槽降级成空串**，不要 `VM_ERROR`：越界/类型不符 → 限流告警 + 空串。
    这是引擎与游戏数据的边界，宁可让剧情走下去。
24. **图层 ID ≠ 栈下标**：`AddLayer` 返回单调 ID；`GetActiveLayer/SetActiveLayer/
    SetComponentShow` 入参是 ID，内部渲染与命中用下标；`RemoveController` 后要同步左移
    各部件的 `controller_no`。
25. **码表正确 ≠ 字形存在**：GBK 模式要用 CJK 字体（fontconfig 动态查，不写死路径）；
    VL-Gothic 不含简体字，表现为方框而纹理尺寸正常。
26. **数组浅拷贝必须给引用元素加自己的引用**（`array_copy_values()` 按 `variable_type()`
    判断）。否则副本销毁时把原件元素一起释放 → 成片 double free。
27. **"哪些类型算引用"只有一个答案**：`variable_owns_ref()`（`include/vm/page.h`）。
    `function_call()` 只给 `AIN_REF_TYPE` 加引用是**有意的**，别再"顺手统一"。
28. **短路分支必须让调用方知道它短路了**：`function_call(0)` 不建帧，`method_call` 若照常
    `set_struct_page()` 就会改掉调用者的 `this`。用 `call_stack_ptr` 前后对比识别。
29. **"元素是接口"的数组 = 2 槽/元素**：分配/增长/计数**三处**一致；`nr_vars` 是槽数、
    `Count()` 返回元素数。`is_interface` 只能靠 `ain->structures[n].is_interface` 识别。
30. **接口值跨页传递时第二槽是小整数**：`copy_page()` 对接口数组奇槽必须原样拷贝 →
    契约 27 的"三处"扩为**四处**（分配/增长/计数/复制）。
31. **泛型容器别拿声明当真相**：元素种类只在页的 `a_type` 里，未定型是 `AIN_ARRAY`
    （`array_type()` 返回 VOID）。写档取自实例，读档从 `flat_array->type` 反推。
32. **存档的 `-1` 是"未设置"，两侧都要认**；三张表索引一律先过 `gsave_index_ok()`。
    `libsys4` 的 `gsave_validate_value()` 是**本地补丁**，升级子模块必须重打。
33. **游戏用"名字后缀"当下标**：`String.GetPart(ref string, Index)` 是**从 Index 截到末尾**
    （三参版才带 Length），且 0 基。曾两次踩：差一位 → `Tab1` 得 -1；按"取 1 字符"实现 →
    `Tab10` 得 `"1"` → 当成 Tab1，`m_btn[9]` 永不初始化。判据：`XSYS4_STR_INT_DBG=1`。
34. **空引用上的方法调用**（`fno==-1`）当前降级为"跳过并记 `[nullcall]`"。这是**缓解**，
    见 `[NULL-IFACE-CALL]`；`XSYS4_NULL_METHOD=0` 复现中止。
35. **带谓词的 HLL 不许"忽略谓词、返回整份拷贝"**。这类 stage-1 桩把"过滤"变成"恒真"，而调用方把它当筛选器用：`Array.Where` 曾因此让 `CompletedTrophy@GetNewCompleted()` 返回**全部**成就，进而叠出 40+ 个全屏模态把编队界面盖住（D158）。实现不了就返回空数组，别返回全集。
36. **部件号段是版本相关的，别照抄旧引擎**。`PE_GetFreeNumber` 曾沿用 Rance 01 的 `1000001000`，而兰斯10 的 AIN 校验 `1～999999999` → `Parts@Release` 的 `Ｐ＿削除` 每次拒绝删除，单局 213 次部件残留（D161）。**旧日志里的 `100000xxxx` 已作废**，换算 `新号 = 旧号 - 100001000`。
37. **「部件被点中」≠「按钮被按下」——引擎必须自己把点击派发给 AIN 按钮对象**（D337）。
    委托存在 AIN `Parts` 对象字段 7（`Parts@SetOnClickEvent`）或 `TextButton` 自身字段 5，
    派发者是 `Parts@OnClick`(29541)，而它**零个 AIN 调用点** —— 这一拍没有任何 AIN 代码负责。
    映射只能扫堆：`Parts.m0` / `TextButton.m3.m0` 等于被点部件号。别再去 `CPartsFunctionSet.m7`
    里找缺口（那条路本作运行期为 0 调用）。
    **一个 TextButton 是四个部件**：锚点 `900000062`(0×0) → 容器 `900000063` → 底板 flat `900000064`(476×78) + 文字。
    所以「点中底板」要按 **`PE_PartsIsUnder(被点件, 锚点)`** 匹配 —— 参数顺序反了就是全屏按钮都点不动（D397）。

38. **`CALLMETHOD` 的立即数是实参个数，不是函数号** —— VM 用 `stack_peek(nargs)` 取 fno（栈布局 `[obj,fno,args…]`）。`--disasm` 曾把立即数当 fno 打印，全表名字都错（`nargs=0`→`NULL`、`nargs=1`→`GetMessageSpeedRate`），照它读出的调用链会整体跑偏（TURNSTALL 就这么走了两周）。现在回溯最近常量 `PUSH` 还原，回溯不到打 `?`——见到 `?` 别编名字。结构成员用 `--struct <名字|号>` 查，`m4.m2.m5` 这类嵌套要先确认类型。 **`DG_CALL` 同理**：宽 10、两个操作数 `dg_no, end_addr`，第二个是委托链走完后的跳转目标（`!dg_ok ⇒ instr_ptr = get_argument(1)`）；只读第一个会把 `DG_CALLBEGIN/DG_CALL/JUMP` 这个 foreach 误读成死循环（D400）。**`SWITCH <no>` 的操作数是编号**（`ain->switches[no]`），不是 case 数也不是地址；case 表用 `--dump-switch <no>` 倒，按 **case 地址**切段才是权威相位表 —— 按 `Phase=N` 赋值语句切会整体错位一格（D403）.

39. **场景结束 = `IsFinish` + 一次命中任何部件的点击**。`SceneTurnStart@Run` 末尾就是 `m_sceneStack.Join()`，而 `Join` = `RegisterEvent; while(!IsFinish) WaitForClick(0); Release`；`WaitForClick`(8309) 只在 `GetClickNumber() > 0` 时返回（`clicked_parts` 由 `parts_input_update` 命中按下时写、`PE_EndInput` 清 0）。所以「按钮派发跑了、`FadeOut`/`SceneStack@Exit` 也跑了」**不等于**场景退出 —— 还差一次点击来喂饱 `Join` 的 while。`parts::IsInputPartsActive`(7243) 判的是 {TEXTBOX,MLTEXTBOX,SPINBOX}=4/7/11 且取反，**不是**按钮判据，恒 false 是正常值（D398）。
---

## 4. 诊断开关（全部默认关，门禁会检查）

<!-- STATS:BEGIN 由 tools/gen-doc-numbers.py 生成，不要手改 -->
**自动生成数字**（禁止手写；完整口径见 `docs/STATS.md`）：诊断开关 **340**（未标注 1）｜ HLL 源码口径 **3587 / 4652（77.1%）** ｜ 假设台账 / 根因编号 / 未结债 **64 / 160 / 36** ｜ 影响面 / 子模块补丁 **33 / 3** ｜ 默认基线 `smoke_quick`: `acts=35 / err=0 / core=0 / quest_map=0`。
<!-- STATS:END -->

最常用的：

| 开关 | 用途 |
|---|---|
| `XSYS4_AUTO_MAP=1` | 启动 4s 后直接 `Rance10@RunGameChapter1`（`:DELAY` 可调），跳过点标题 |
| `XSYS4_AUTO_PARTY=1` | 地图装载后直接 `SceneQuestMap@OpenParty`（备用；正常走真实点击） |
| `XSYS4_DUMP_AT=<hex>[,n]` | **原生断点**：停在该 ip，打印局部变量 / `this` 页（含成员数组）/ 字符串内容 / 8 帧栈 |
| `XSYS4_MC_WATCH=<hex>` | 只在一个 `CALLMETHOD` 站点打印 nargs/fno/obj/接收者成员 |
| `XSYS4_MC_SLOT_DBG=1` | `nargs` vs `function_argument_slots()` 不符时报警（契约 2 的判据） |
| `XSYS4_BADSTRUCT_DBG=1` | `this` 结构号 ≠ 函数所属结构号，打 `[badstruct]` / `[rebuild]` |
| `XSYS4_INPUT_DBG=1` | 命中候选表 + `[inp]`。**限流**：前 40 帧 + 点击帧 |
| `XSYS4_PARTS_NO_BASE=<n>` | 改动态部件号起始基址（默认 `900000000`；`=1000001000` 回退到旧的越界行为，用于 A/B）|
| `XSYS4_MSG_TRACE=<type>` | 队头消息类型等于该值时，打印 AIN 问过的每个消息访问器（`[msgt]`）|
| `XSYS4_ICAST_DBG=1` | 只打**失败**的 `X_ICAST`：目标类型号 + 源对象的真实页类型/结构号（`[icast]`）|
| `XSYS4_CLICK_DBG=1` | 跑测脚本侧：每次点击的 view/win 坐标、窗口几何、落点窗口 |
| `XSYS4_PARTS_DUMP=1` | 每次活动装载后快照"当前显示的部件"（no/ctrl/z/pos/尺寸/UC 名） |
| `XSYS4_DUMP_BTN=1` | 每次点击派发前把堆里全部 `TextButton` 列一遍（部件号/委托数/命中盒/父号/uc 标志），前 40 次 |
| `XSYS4_PARTS_EVENT_DBG=1` | 点击派发的匹配过程：命中件、候选按钮、坐标兜底结果（`[pev]`）|
| `XSYS4_CTRL_DBG=1` / `XSYS4_LAYER_TRACE=1` | 图层 show / 遮挡判定 / 栈操作 |
| `XSYS4_MEM_STAT=1` | 每 2s 一行 `[mem]`：heap_slots/live/pages/strings/rss/textures |
| `XSYS4_HEAP_LIVE_LIMIT=<n>` / `XSYS4_RSS_LIMIT=<MB>` | 存活对象 / RSS 硬闸（默认 50 万 / 关） |
| `XSYS4_HLL_TRACE=<lib>,<fno>` | 某 HLL 调用的实参页形状 |
| `XSYS4_FN_DUMP=<fno>` | 某 AIN 函数被调用时打印 `this` 与实参（比 `CALL_TRACE` 省得多） |
| `XSYS4_DG_PAGE_DBG=2` | delegate 页槽类型 / seq 全量跟踪（`[DG-PAGE-TYPE]` 用） |
| `XSYS4_DG_DRIFT=1` | 委托循环：`DG_CALLBEGIN` 记 `sp`，每次 `DG_CALL` 比对，差格即报 `[dgdrift]` + 上一次派发的回调名 |
| `XSYS4_STR_INT_DBG=1` | `String.GetPart` 输入/输出 + `Int()` 读到的文本（**按内容过滤，不限流**） |
| `XSYS4_NULL_RET=1` | 空引用调用降级时补一个 `-1` 返回值，让净栈效果与正常调用一致（默认关，A/B 用） |
| `XSYS4_SP_TRACE=<fno>` | 该函数逐指令 `(ip,sp)` 进环形缓冲，**退出时栈不平才倒出来**（`[spr]`） |
| `XSYS4_GSAVE_DBG=1` | 读档逐条打印数组类型全局 |

**探针纪律**：限流探针的"没有输出"不等于"没有发生"。判断输入是否丢，要同时看
`xdotool getmouselocation` 的 `window` 字段、点击前后截图、`PE_GetClickPartsNumber()`。
（债 `[PROBE-GATED]`）

---

## 5. 纪律

1. **跑测只在独立 Xvfb**（`:90+`）。真实桌面跑会打断用户操作，也可能吃满内存。
2. **跑测必须限内存**（`run-headless.sh` 自带 3G）。历史上两次把整机推到 OOM。
3. **单一信息源**：每类信息只在一处定义 —— 状态/契约/卡点=本文件（`docs/STATUS.md`），
   债务=`docs/TECH_DEBT.md`，
   假设=`docs/HYPOTHESES.md`，影响面=`docs/IMPACT.md`，工具链=`docs/SDK.md`，
   离线工具参数=`docs/OFFLINE.md`，数字=`docs/STATS.md`（生成）。
   **其余文档只能写链接或一句指针，不得复制会过期的副本**；`STATS.md`/`SWITCHES.md`
   由脚本生成；历史进 `archive/`（只读）。
4. **文档只写结论**：STATUS/TECH_DEBT 单条不超过 3 行排障叙述，过程进 `archive/`。
5. **重构完成 = 编译通过 + `check_core_deps.py` PASS + 端到端跑一次**；改代码/文档后跑 `gen-switches.py` 与 `gen-doc-numbers.py --check`，数字腐化即失败。
   `--check` 现在覆盖**五类**腐化，不只是数字：① 数字/开关/台账计数漂移；② 文档结构（契约编号重复、孤儿表格行、已结项留在未结区）；③ **卡点挂的债标签是否真实存在且未清偿**（防「卡点过期」）；④ **文档地图是否声明了每个 `.md`**（防「文档悄悄游离在治理之外」）；⑤ **`AGENTS.md` 是否存在且指向本文件**（仓库内优先，干净 clone 也查得到；防「压缩上下文后丢核心目标」，D291/D501）。
6. Core Layer 不得依赖 Linux 头文件、不得写死绝对路径。
7. **分支**：`main` 是唯一主线（SDL3 后端），日常提交与推送都在这里；`sdl3` 只是它的等价指针，
   `rance10-native` 是 SDL2 时代历史（只读）。**不合并上游**——本 fork 已越过上游覆盖范围，
   上游改动只在需要查格式语义时参考。切主线前的旧快照链在 `main-archive-20261119`（只读，可回滚）。
7. **状态文档必须在版本控制内**（D273）。此前 `README.md`/`TECH_DEBT.md` 放在工作区根，
   而根目录不是 git 仓库 —— 项目最重要的两份文档改了无法提交、也没法回滚。
   现在它们是 `docs/STATUS.md` 与 `docs/TECH_DEBT.md`，随仓库走。
   **新增状态类文档时先确认它落在仓库内**，否则等于没纳管。
8. **必须有 `AGENTS.md`，且它只许是指针 + 纪律**（D291；D501 起仓库内一份为准，工作区根一份供 harness 注入，两处同步）。
   原因：agent harness 只把 `AGENTS.md`/`CLAUDE.md` 注入**系统提示**，而本文件是
   普通文件 —— 读过才进对话，一压缩就被摘要掉，于是「压缩后忘了核心目标是移植兰斯10」。
   它**不得复制** §0 卡点（写拷贝必然过期，D264–D269 就是这么白跑几轮的），
   卡点唯一定义仍是 §0 这一屏；`gen-doc-numbers.py --check` 兼管存在性与体积。

---

## 6. 文档地图（四层信息架构）

> **单一信息源**：每行「职责」就是该类信息唯一的定义处，其它文档引用时只能链接，不得复制。
> ① **入口层**＝每次会话开场必读；② **工作流层**＝攻当前卡点时读；
> ③ **知识层**＝遇到具体问题查字典；④ **生成层**＝脚本维护，禁止手写。
> 仓库级指针页与上游自带文件不承载状态；历史全文进 `archive/`（只读）。

| 层 | 文件 | 职责 | 读它的时机 |
|---|---|---|---|
| ① 入口 | `docs/STATUS.md` | **状态唯一源**：现状 + 契约 + 卡点 + 纪律（D273 前叫工作区根 `README.md`） | 每次会话开场 |
| ① 入口 | `docs/TECH_DEBT.md` | 未结债（A 结构性 / B 会炸 / C 长尾）+ 已清零索引 | 决定下一步做什么 |
| ① 入口 | `README.md` | 仓库指针页：定位/构建/补丁/门禁/分支；**不写状态** | 单独 clone / 要构建时 |
| ① 入口 | `AGENTS.md` | agent harness 注入的会话上下文（核心目标 + 必读三份 + 纪律）。**不写状态**，卡点只指向本文件 §0。仓库内一份供门禁/干净 clone；工作区根一份供注入，两处内容同步 | 每次会话开场（由 harness 自动注入） |
| ② 工作流 | `docs/HACKS.md` | **默认开启的 hack 清单**：每条写「它假设了什么 / 真语义应该是什么 / 怎么判定可以删」。不重复台账（现象与清偿条件在 `TECH_DEBT.md`），只回答「为什么默认就开着」与「怎么安全关掉」 | 改这部分行为 / 想关掉某个 hack 时 |
| ② 工作流 | `docs/HYPOTHESES.md` | 假设台账：可证伪判据 + 证据位置 + 改判链，证伪不删 | 开工前看「当前待验」 |
| ② 工作流 | `docs/IMPACT.md` | 影响面清单：影响场景 / 必重跑闭环 / 回退方式 | 改跨模块代码之前 |
| ② 工作流 | `docs/HLL-L3.md` | 第一章 121 个 HLL 的 L2/L3 达标计划（8 批）+ 逐函数台账（台账块脚本生成） | 做 HLL 实现前 |
| ③ 知识 | `docs/SDK.md` | 工具链入口：`xsys4` 命令、动作序列、跑测配方、日志前缀 | 动手之前 |
| ③ 知识 | `docs/RENDER-BACKEND.md` | 渲染后端决策记录：SDL3 / Vulkan / SDL_GPU / GLES3 的可行性与成本 | 想动图形层之前 |
| ③ 知识 | `docs/3D-SEMANTICS.md` | 3D 设置的语义规格：`CAS3DSetting` 17 项 Get/Set 函数号、`3DConfig.vsf` 格式、渲染层对象（`CAS3DStage`/`CSealEngine`/`CParts3DLayerManager`）、HLL 面仅 7 个。**设置「改→存→读回」已验证可用**，缺的只有预览渲染 | 碰 3D 设置 / 做 3D 预览之前 |
| ③ 知识 | `docs/OFFLINE.md` | 离线工具参数/模式 + HLL 全量普查方法 | 用离线工具时 |
| ③ 知识 | `docs/GUIDE/` | 深层方法论与契约，对外成书。**定位是「判据与陷阱」，不是状态**：它只在**修订记录**里引用 D 号（说明"这一版补了哪条判据"），正文不写当前进度/卡点。读它要判据，读 `STATUS.md` 要现状 —— 两者不要互相替代 | 要判据 / 方法论时 |
| ③ 知识 | `tools/MAP.md` | `tools/` 目录分层与脚本分工 | 加 / 找脚本时 |
| ③ 知识 | `tools/offline/ex_dump.c` | EX（.pactex 明文）块结构 dumper：块数/类型/标量/列表/表格，用来回答「活动文件那个元数据块在第几块、是什么」（D498：EndKey 列表就是这么找的） | 活动文件元数据缺失时 |
| ③ 知识 | `tools/offline/flat_dump.c`（+.md 用法） | flat 关键帧/时间线离线分析器：逐帧 pos/scale/area/origin/align/alpha（flat 渲染对不齐时先看声明形态，D498 标题按钮即此类） | flat 渲染对不齐时 |
| ③ 知识 | `tools/offline/flat_talt_dump.c` | flat **TALT 图集**分析器：解出内嵌图集（AJP/QNT）成 PPM+alpha、按 meta 区域算内容包围盒、库名/meta 名按 hex 打出（meta 名 XOR 0x55 才是真名）。图集子区域画错时先看它 | TALT 图集/子区域渲染异常时 |
| ③ 知识 | `docs/PROJECT-MANAGEMENT.md` | 工程管理复盘，**面向用户/管理者；AI 会话不读** | 带团队 / 立规矩 / 复盘 |
| ③ 知识 | `docs/MANUAL-INDEX.md` | 官方手册索引 + 图片陷阱 + 验收判据（**不含当前状态**） | 对照手册验收界面 / 查按键时 |
| ③ 知识 | `.github/` | CI 与发布资产：`workflows/build.yml`（云编译 + tag 发布）、`release-notes.md`（Release 页正文，随每次发版改）、`README-RUN.txt` / `run.sh`（二进制包内的运行说明与启动包装） | 改 CI / 发版时 |
| ③ 附件 | `game_compatibility.md` | **上游自带**英文兼容性表，与本项目无关；原位保留、不纳管 | 不读 |
| ③ 附件 | `notes/` | **上游自带**英文技术笔记（`system4` / `parts-engine` / `language-update`，来自 upstream 提交 `cc199dc Add notes directory`，2023-04）；讲的是 System4/PartsEngine **格式与接口的跨游戏演进**，不是兰斯10 移植结论。原位保留、**不纳管**（不随本项目管理，也不得当作结论引用） | 查格式语义时可参考，**结论一律以 `docs/GUIDE/` 为准** |
| ③ 附件 | `test/Source/`、`tools/patches/`、`tools/dev/patches/` 下的 `README.md` | **上游自带**占位说明；原位保留、不纳管（`tools/MAP.md` 已说明 `tools/dev/patches` 是「只读参照，不要重跑」） | 不读 |
| ④ 生成 | `docs/MANUAL/` | 官方手册全文 md + 随附图片（`gen-manual.py` 生成，禁止手改） | 全文检索 / 对照界面基准时 |
| ④ 生成 | `docs/STUBS.md` | HLL 未实现桩工单（`gen-stubs.py` 生成）：三种桩形态（TODO / WARN / STUB）+ 按文件分组 + 「日志里真的被调用过」标注。**填桩从这里领活** | 要填桩 / 看还剩多少时 |
| ④ 生成 | `docs/SWITCHES.md` | 开关总表（`gen-switches.py` 生成） | 查开关用途 |
| ④ 生成 | `docs/STATS.md` | 项目数字（`gen-doc-numbers.py` 生成，`--check` 校验） | 核对数字 |
| 历史 | `archive/` | 全文 / 取证链 / 阶段报告（含原 `PROJECT.md`、`HLL-GAP.md`），**只读** | 需要完整证据时 |

## D577/D578：全新开局的开始画面卡死 —— 全屏点击的委托下标是 1

检查点恢复路径此前一直能进战斗，但把 `XSYS4_BOOT_RESUME` 去掉、从标题全新开局时，引擎只装载 `Game/Omake/SceneStartScreen:0`（3 parts）与 `Game/Omake/NetworkConfirmation:0`（6 parts），画面全黑、点击无响应；此前"从标题开始"的画面其实是检查点恢复叠出来的。

取证：`XSYS4_PARTS_DUMP` 显示 `SceneStartScreen` 三件部件 EX 尺寸都是 0x0、`ck=0`；补整屏命中区后尺寸变 `1920x1080`、`ck=1`，但注入点击仍无 `[flow] CAP`。`XSYS4_AUTO_CLICK` 产生的空点消息带 `parts=0`，`delegate_index` 走默认 0；把全屏点击的委托下标改成 1 后，`SceneStartScreen` 能推进并装载 `Game/Title/SceneTitle:0`。

代码：`src/parts/input.c` 空点也发整屏 `MOUSE_CLICK_AIN`（`XSYS4_EMPTY_CLICK_OFF=1` 关）；`src/parts/activity.c` 给名字含 `SceneStartScreen` 的 0x0 部件补视图尺寸与 `SetClickable`（`XSYS4_STARTSCREEN_OFF=1` 关）；`src/parts/message.c` 全屏点击默认 `delegate_index=1`（`XSYS4_WHOLE_CLICK_DI` 覆盖）。`src/parts/text.c` 解析 parts 文本里的 ASCII `[r,g,b]` 内联色标。

实测：`Invalid CG name`=0、`にパーツ`=0；检查点战斗仍能打完（`ProcessAttack` 10、`CheckEndBattle` 16、`RunWinLoseView` 5）。全新开局仍未稳定复现到标题（偶发成功一次），是当前第一卡点。二进制 md5 `776701d13aa559c17990418082c28624`（干净树重建）。

## D579：开始画面不是在等 IsFinish / 点击计数

四条路全部证伪，`SceneStartScreen` 始终不退出（场景列表只有 `SceneStartScreen:0` 与 `NetworkConfirmation:0`）：

| 试法 | 结果 |
|---|---|
| 给 layer=1 场景栈写 `IsFinish=1` | `fin=1` 写入，场景不动 |
| 直接 `vm_call(SceneStack@Exit, 29658)`（带/不带 `true`） | 返回后 `fin=1`，场景不动 |
| `PE_SetActiveController(0)` 切到开始画面所在控制器 | 切换成功（`was 3`），点击仍 0 次 CAP |
| `GetClickNumber` 第 600 次轮询返回 `900000029` | `[fclick]` 打印，AIN 无反应 |

硬事实：

- 部件树正常：`SceneStartScreen` 根/`Caution`/`Logo` 均 `1920x1080 ck=1 pc=0 ctrl=0`；`NetworkConfirmation` 全在 `ctrl=1`，两个 `200x30` 按钮 `ck=0 pc=0`，文字子件 `pc=1`，位置 `(725,778)` / `(725,872)`。
- xdotool 按钮事件 SDL 收不到：按住 1 秒，`[inp] clicking` 仍恒 0（鼠标位置会更新）；`XSYS4_AUTO_CLICK` 注入能置 `clicking=1`，但没有 0→1 按下沿，`click_down_parts` 恒 0，无 `[flow] CAP`。
- 窗口有两个：`0x800655` 是 `mutter-x11-frames` 包装窗口，`0xa00033` 才是 `xsystem4` 客户窗口（都 `1920x1080+0+0`）；`xwininfo -root -tree | awk '/xsystem4/'` 抓到的是包装窗口，`xdotool search --name xsystem4` 返回两个 id。

正面：检查点从标题点 `(665,720)` 后，日志新增 `Game/Quest/SceneQuestMap:0`、`QuestMapFrame:0`、`QuestMapHpView:0`、`QuestMapSelectionButton:0`、`Game/QuestSelect/SelectionMover:0` —— 标题 → 主界面逻辑成立；但客户窗口截图仍是标题按钮 + 战斗 HUD，主界面没有自己的绘制层。

实验代码已回退（`src/vm.c`、`src/parts/input.c` 回 `fb0c3ee8` 版本），工作区干净。

## D580：flat 名的 GBK→UTF-8 解析（标题菜单恢复）

`PE_SetPartsFlat` 之前只按 `filename->text` 原样查 `ASSET_FLAT`。EX 里的 flat 名是 GBK 原始字节，而 `asset_manager` 打开归档时已用 `conv_archive_name()` 把条目名转成 UTF-8，导致 `标题界面\シス／标题／背景`、`标题界面\シス／标题／商标／点击前` 等非 ASCII flat 全部装载失败。`SceneTitle@0` 把标题按钮组的 alpha 置 0 后，`SceneTitle@FadeInButton` 依赖的 flat 完成事件永远等不到，标题按钮因此不可见、不可点。

代码：`src/parts/flat.c` 新增 `flat_find_asset()`，先按原名查，未命中再 `sjis2utf` 重查（只影响 flat 资源名）。构建通过。

实测：`XSYS4_FLAT_DBG=1` 下两条标题 flat 变为 `SetPartsFlat ok ... libs=3/6`；默认零开关跑测 `fresh15` 从 `SceneStartScreen → NetworkConfirmation → SceneTitle → SceneQuestMap` 装载成功，`SceneQuestMap`/`QuestMapFrame` 等 6 个活动加载，`malloc/core` 0。日志 `logs/live_flattest.log`、`logs/live_fresh15.log`。

残余：地图 CG `地图／世界地图基本`、`地图／レイヤー／世界地图魔物界雲` 仍被游戏打印 `■没有CG`；`CGManager.IsExist` 直接按 GBK 名查 UTF-8 归档键，后续要做同类编码解析，但直接改 `CGManager`/`asset_manager` 的试验会触发堆破坏，暂不采用。

## D584：活动实例去重误杀（BattleApSphere:0/:1）

`activity_read` 的同名替换逻辑用 `strstr(a->name, file->text)` 找重复。`file->text` 是 `Game/Battle/Ap/BattleApSphere`，而 `a->name` 分别是 `...:0` / `...:1`；加载 `:1` 时会把 `:0` 当成重复释放。实际日志中 `BattleApSphere:0/:1` 连续装载后只剩一个实例，AIN 的 `GetActivityPartsNumber("...:0", "ApCost")` 因此恒 0，报「にパーツが見つかりません」。

代码：`src/parts/activity.c` 增加 `activity_instance_no()`；basename 重复匹配时，如果新旧名字都带实例号且不同，则跳过，不互相释放。备份 `~/backups/activity-instance-20261209/activity.c.bak`。构建通过；`fresh18` 全新开局仍正常到 `SceneQuestMap`（`map=1`、`ERROR=0`、`malloc/core=0`）。战斗内 `BattleApSphere` 的 AP 球复验待下一轮跑测。

## D585：地图剧情事件（ReplayMemoDialog）与战斗检查点尝试

`XSYS4_AUTO_MAP=1 XSYS4_AUTO_MAP_ROUTE=10000:15000`、120 秒自动跑测：`SceneQuestMap` 正常装载，`MessageWindow01_talk` / `NamePlate` / `ReplayMemoDialog` 出现，但未进入 `Game/Battle`；日志末尾出现 `heap.c: heap_double_free: double free of slot 1065 (VM_PAGE)`。这说明当前战斗前阻塞点在地图剧情事件与 `ReplayMemoDialog` 的关闭/推进链路，先修这条，再生成当前版本战斗检查点复验 `BattleApSphere`。日志 `logs/live_battle3.log`。

## D586：TextButton 用户组件的 alpha 点击门

`ReplayMemoDialog` 的「过后查看」按钮是 `ck=0 / alpha≈0` 的 TextButton 用户组件（H043 曾记录），当前 `parts_update_mouse()` 的 `click_eligible` 仍要求 `global.alpha > 0`，会把这类按钮排除在点击捕获之外，地图剧情事件因此可能停在 `ReplayMemoDialog`。

代码：`src/parts/input.c` 对 `uc_object == "TextButton"` 放行 alpha 门（只放行用户组件，不影响其它透明全屏件）；备份 `~/backups/uc-textbutton-20261209/input.c.bak`。构建通过；`fresh21` 全新开局回归正常进入 `SceneQuestMap`（`map=1`、`ERROR=0`、`malloc/core=0`）。`ReplayMemoDialog` 的实际关闭链需下一轮专门跑测。
## D588：真实桌面跑测默认全屏

`run-headless.sh` 在 `XSYS4_REAL_DISPLAY=1` 且调用方未显式给 `XSYS4_FULLSCREEN` 时，默认导出 `XSYS4_FULLSCREEN=1`：GNOME/mutter 的 `_NET_WORKAREA` 会把窗口压成 1854x1011（SCALE≈0.936），全屏后窗口为 1920x1080、SCALE=1.000000。桌面截图继续使用 `XSYS4_SHOT_DIR` + `engineshot`，不使用 `import`/`x11grab` 抓 GL 窗口。验证：`desktop5` 无显式 FULLSCREEN 时输出 `WIN=1920x1080 VIEW=1920x1080 SCALE=1.000000`。
## D590：地图 CG 的真实装载路径（SceneQuestMap 画面恢复）

`CGManager.IsExist`/`GetInfo` 已经能解析地图 CG 的 GBK 名，但 `parts.c` 的 `parts_cg_set()` 仍直接调用 `asset_cg_load_by_name(cg_name->text)`，GBK 原始名查不到 UTF-8 归档键，于是 `CGManager.IsExist=1`、`SetPartsCG` 却静默失败，地图仍黑。

代码：`src/parts/parts.c` 的 `parts_cg_set()` 改用 `cg_resolve_name_shared()`（`construction.c` 暴露的同一套 GBK→UTF-8/全角归一化解析）查询后再 `asset_cg_load_by_name`。备份 `~/backups/d590-20261209/parts.c.bak` / `construction.c.bak`。

验收（`desktop8`，VM 真实桌面全屏）：`SceneQuestMap` 全屏截图变为完整世界地图（赫尔曼/利萨斯/魔物界/自由都市/JAPAN 等），3.6MB PNG；`SceneQuestMap` 装载 1 次、`ERROR=0`、`malloc/core=0`。截图 `/tmp/deskshots8/shot_001.png`。
## D589：地图 CG 的 CGManager 名解析（窄修复）

`CGManager_IsExist/GetInfo` 直接按 AIN 的 GBK 原名查 UTF-8 归档键，地图名 `地图／世界地图基本` / `地图／赫尔曼基本` 等恒为 0，游戏跳过地图绘制并打印 `■没有CG`。`src/hll/CGManager.c` 增加 `cg_map_gbk()/cg_map_name()`：只对原始字节含 GBK「地图」(B5 D8) 的名字做 `sjis2utf` 回退，避免 D587 的全量转码在 boot 期触发堆破坏。验证：`desktop6` 地图相关 `没有CG` 归零、`malloc/core=0`；后续 D590 再把实际 `parts_cg_set()` 装载路径接上后，`desktop8` 世界地图完整出图。
## D592：归档键恢复原始 GBK（静默缺 CG 的根因）

D576 把 AFA/Flat 归档键统一转成 UTF-8，但 AIN 侧大量 CG 名仍是原始 GBK 字节；`D589/D590` 只在少数路径做了转换，导致 `没有CG [立／？？？]`、`没有CG [背景／？？？]`、`没有CG [シス／ＡＤＶ／壁纸／？？？]` 等静默缺图，角色立绘和 ADV 背景因此不画。D592 把 `asset_manager.c` 的两处 `afa_open_conv(..., conv_archive_name)` 改回 `afa_open`，让归档键与 AIN 原始名直接一致；`CGManager_IsExist` 的 CG 名转码 helper 同步退化为直通。

验收（`desktop13`，VM 真实桌面全屏 1920x1080）：
- `SceneQuestMap` 装载，`没有CG` **0 条**、`[cgmiss]` **0 条**
- `Game/Adv/MessageWindow01_talk` + `NamePlate` 正常装载
- 截图 `shot_001.png` 出现完整 ADV 画面：战舰背景、希露立绘、名牌、对话框
- `error/malloc/core=0`

## D593：第一章从 ADV 推进到 Turn 1 / QuestSelect

`desktop14` 已在 VM 真实桌面全屏确认第一章 ADV 完整出图（希露立绘、战舰背景、名牌、对话框；`没有CG=0`、`[cgmiss]=0`、`malloc/core=0`）。`desktop15/16` 继续用 Ctrl 快进推进到 **Turn 1「开始」**；点击 `960,735` 后进入地图/任务链，`desktop17/18` 已装载 `AdmiralView01/02` 与 `AdvQuestInfo`。当前 `Game/Battle` 仍为 0，下一步定位 `SceneQuestSelect` 的实际选关点击点并进入第一场战斗。

## D596：QuestMapSelectionButton 前释放 NamePlate 旧点击层（第一章战斗入口打通）

真实流程（标题→第一章→ADV→ReplayMemoDialog→QuestMapSelectionButton）中，ADV 的 `Game/Adv/NamePlate:0` 没有及时释放，留下 `900000405/900000406` 两个 1920x1080、`z=1<<30` 的 `PARTS_RECT_DETECTION` 点击接收件；点选关按钮时 `EndInput clicked=900000406`，`QuestMapSelectionButton` 的真实按钮永远收不到点击。

`activity_read()` 在装载 `QuestMapSelectionButton` 前释放所有 `Game/Adv/NamePlate` / `NamePlateEvent` 活动（`[D596]` 日志 `release stale`）。验证 `desktop39`：`QuestMapSelectionButton` 装载、`EndInput` 不再被 900000406 独占、`Game/Battle` = **32**、`BattleApSphere:0..5` 装载、`malloc/core=0`。第一章第一场战斗入口打通。
