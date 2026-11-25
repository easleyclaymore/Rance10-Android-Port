# 技术债

只列**未结**项。每条：**现象（≤2 行）→ 清偿条件**。排查过程在 `archive/`（全文快照 `TECH_DEBT-全文-20261125.md`），方法论在 `Rance10_Port/xsystem4/docs/GUIDE/`。

分级：**A 结构性**（错一处污染所有模块）→ **B 会炸的**（当前不挡路但随时引爆）→ **C 长尾**（冻结记账）。

---

## A. 结构性（主线挡路项）

| ID | 位置 | 现象 | 清偿条件 |
|---|---|---|---|
| `[MEM-LIVE-LEAK]` | 引用计数族（未定位到单一函数） | 槽回收打开后 `live` 仍 ~300 对象/秒线性涨（`pages` +150/s）。单个很小，RSS 平稳 ~305MB，**不是 OOM 主因**，不挡主线 | 按 `XSYS4_MEM_STAT` 的 `live` 斜率做基线；用 `XSYS4_SLOT_ID` + `[mem]` 按 page 类型分组缩围。冻结到主线通后再攻 |
| `[CH1-CLEAR]` | 主线：第一章通关 | 剩两条：① 战况播报屏 `NumberJp2` 拿到 -1、数字显示 `12345678`；② 布局盒 `900000760/766/772` 的 hitbox 被写成视图尺寸 (1920,1080)。**技能选卡链已打通**（D537/D538/D543：按钮可点 → 面板可点 → `RunSelectedSkill` 执行） | ① 查 `NumberJp2` 数值来源链；② 布局盒尺寸按内容重算。判据：结算画面数字正确、伤害结算后能继续下一回合 |
| `[WAITFORCLICK]` | `SceneStack@Join`/`WaitForClick`(8309) | 读/写都是 `global[2]`、Exit(29658) 链完整（D518 证伪了槽号不一致）。d778 实证场景栈（层 5）m7 出现过 1——**场景能退出，卡的是上一层栈的接续**。头号嫌疑：**多栈实例错位**（Exit 的 `this` ≠ Join 自旋的 `this`） | 修稳定到 TurnStart 按钮的配方（`until:` 等特征+充足预算），点按钮后抓 `[hang][scst]` 全景，核对 Exit 与 Join 的 `this` 是否同一实例。判据：Exit 后 Join 返回、新活动加载 |
| `[BATTLE-FULL-RUN]` | 打不满 10 回合（主线链） | **D551 更正 D550**：`[call] this=` 打的是**调用者**帧（probe 在 push 新帧之前），所以「Exit 的目标 ≠ Join 等的对象」是探针假象；`XSYS4_THIS_TRACE` 实测 `obj==this`（dr112）。**真卡点（D555）**：`SceneBattle@ProcessEnemyAction`(24923) 里 `if (IsEnemySkillActionFailed(a)) continue;`（0x3C1E26 → 0x3C1D5A）**恒真 → 无限重试不返回**（dr127：循环头 10 / 失败分支 6 / 继续分支 0 / RETURN 0），于是 `ProcessPostPlayerTurn` 到不了尾部的 `StartRound`（0x3BE42A ipwatch 全程 0 次）。再往下走的是 `!IsAvailable` 分支（0x3C1F10 命中 8，条件求值分支 0）：`EnemySkillAction.m_isAvailable==0`，而该结构 ctor(37445) 默认置 1、`IsAvailable::set`(27747) 全程 0 次调用 —— 这批实例根本没跑构造函数 | 查明这批 `EnemySkillAction` 的创建路径（`Array.Alloc` 的结构体元素会走 `s->constructor`，但实测 `[ctor] struct=988` 一条都没有）；判据：`IsAvailable::set` 出现调用，且 `StartRound` 次数 = 点击数（`ProcessPostPlayerTurn` 能走到 0x3BE42A） |

## B. 会炸的（潜伏雷，不挡路）

| ID | 位置 | 现象 | 清偿条件 |
|---|---|---|---|
| `[RESUME-PARTS]` | `XSYS4_BOOT_RESUME` 检查点恢复 | **D523 量化（d835-d840）**：VM 侧恢复已通（快照拍+恢复、跳过标题/剧情），但恢复后 **活动装载 0、AIN trace 全 0**——执行流停在输入等待：parts 是 C++ 侧状态不在快照里，点击无接收对象 → 死锁（dr1/dr2）。**这是 debut 迭代周期唯一的大杠杆**：真实流程到战斗 ~800s（其中剧情 650s、**1.8s/句** 为 AIN 侧节奏，`--msgskip-delay` 默认 0 无加速空间；AUTO_MAP 后门到 TurnStart 也要 900s 且不经选择卡/战斗） | **[D526 已落地一半]**：① 部件号游标读写（`PE_GetFreeNumberCursor`/`Set`）+ 活动名按装载序导出（`activity_collect_names`）；② 采集写侧车 `<path>.acts`（游标+活动序），恢复读侧车 → 游标复位 → 按序 `activity_read` —— **resume10/dr4 实证 25 个活动完整重建**、部件号段回到快照值。③ 坑：`.acts` 里 act->name 带 `:N` 实例号，activity_read 的 asset 查找不吃后缀（rebuilt=0），恢复侧已剥。 **残余障碍 = controller/层状态**（`ctrl_stack`/`layer_show`/`cover` 也不在快照里）：重建后部件挂错层，`[inp]` 候选空、点击无 `CLICKED`。 | **D527 已补图层栈**：`PE_SnapshotControllerStack`/`Restore`（nr/active/next_id + 每层 id/show/opaque），采集写 `<path>.ctrl`、恢复先读它再重建活动。dr5 实证 7 层（id 1/3/5/7/9/11/13、active=6）完整恢复、25 活动重建。**残余障碍 = 点击捕获**（dr8-d10）：`RANCE10_CLICK_HOLD=0.8` 拉长按住后 `clicking=1` 出现 42-57 帧（采样问题解决），SDL 事件确认到达（`[mouse] btn=1 state=1`）、候选表 60 行非空。但 `clicked_parts` 仍 0，且 **`[cap] 按下帧 sorted_nr=1`** 与同帧候选打印 60 行**矛盾**——同一 `PE_UpdateInputState` 两次调用的部件列表不同（疑 `sact_Update` 与 `vm_frame_pump` 双路径 + `input_active_layer_only` 的 active_idx 在其中一次为有效值）。另注意候选行 `ctrl=6` 而恢复的层 id 表 `{1,3,5,7,9,11,13}`——`parts->controller_no` 存的是**栈下标**（parts.c:233），与 D481 的「键不一致」同族。**[D529] 已修两层归属**：`activity_collect_snapshot` 导出「活动名+层归属」（`name<TAB>ctrl`），恢复侧逐活动 `PE_SetActiveControllerIndex` 后再装载。dr11 实证：按下帧候选 **1 → 17**（层过滤不再清空）。**[D530/D531] 执行流已打通**：① 侧车首行存 `cursor ip`——rsave 的 `instr_ptr = return_address - 6` 写读对称、本身没错，但快照点是任意指令（dr14 实证 ip 精确落回 `0x36D0B2 CALLMETHOD->RunBattleEvent`）；② **真根因 = `save_stack_to_rsave` 的 `stack_size = stack_ptr - 2`**（只对「SYS_RESUME_SAVE 挂起」成立，栈顶是该 SYS 的实参）。任意点快照栈顶不是实参 → 丢两个真实值 → CALLMETHOD 参数错位、调用目标跑偏（dr14：本该 23489 却去调 28592）。改 `vm_save_full_stack`：采集走完整栈、原生挂起仍 -2。**dr15 实证**：`23489=1`、`26388(RunBattleSceneSet)=1`、`Game/Battle` 装载 69 条、0 ERROR——恢复后 AIN 完整执行战斗装载。 **[D532/D533] 已可用**：③ 侧车每活动加第三列**部件号列表**，恢复时 `PE_PushNumberHints` 按原号精确分配（hint 不推进 cursor，AIN 之后装载的新活动仍从快照 cursor 起，序列一致）；④ 恢复后**图层 show 默认全开**（快照时战斗层 id=7 是 show=0，AIN 恢复后不会重开 → 213 个候选全 vis=0；dr17/dr19 对照确认），`XSYS4_RESUME_SHOW_ALL=0` 回退；⑤ active **不还原**（AIN 装载战斗活动沿用当前 active，还原成快照的 6 反而挂错层，dr20/dr21 对照）。**判据全达标**：dr19/22 `CLICKED parts=900001000`、`GetClickNumber #317 -> 900001000`、`Game/Battle` 139 条、推进到 `Battle/Damage/HealView`，0 ERROR。**[D535] 点击链路已确认可用，元凶是跑测工具的逐步截图**：dr30 手工 Xvfb（无截图）3/3 全中；dr32 走 run-live 时 `xwininfo -root -children` 变 0 children、指针落回 root(927)；**dr35 `RANCE10_NO_STEP_SHOT=1` 后同样配方 3/3 全到**（`[mouse]`=6，三次 ptr 都在游戏窗口）——元凶是 `shot()` 的 `ffmpeg -f x11grab`（GL 繁忙时挂住、6s 超时被 SIGTERM 后 X 留在异常状态）。已改为**默认不逐步截图**（`RANCE10_STEP_SHOT=1` 显式开）。dr36 复验：4 次点击 `[mouse]`=8 全到、`[capd]` 55 帧、`CLICKED` 5 次；剩 `GetClickNumber` 只读到 1 次 = 全局 `[CLICK-FLAKY]` 的 BeginInput/EndInput 时序（正常流程同量级，非恢复缺陷）。**另一条（非恢复特有）**：日志里 `SmallSkillButton02:0 にパラメータ OnceUsed…` 在正常流程 debut9 也出现 6 次，可忽略。 |
| `[VM-ERROR-HANG]` | boot 期 `vm_stack_trace()` | boot 期 VM_ERROR **既不打印也不退出**（D498：group 失配假死 >240s 即此机制），任何 boot 期新路径踩到 VM_ERROR 都是无声卡死 | 复现后 gdb 抓 `vm_stack_trace()` 对空调用栈的行为，改成「boot 期也打印并 exit」。判据：boot 期 VM_ERROR 可见且进程退出 |
| `[STRUCT-LAYOUT]` | `method_call` + `alloc_struct` | D135/D145/D154 修完后 `this=1` 与委托帧漂移不再出现；`XSYS4_STRICT_REF=1` 尚未做整体回归 | 编队路径稳定后跑一次 `XSYS4_STRICT_REF=1` 全量回归，再清账 |
| `[BAD-SLOT-REF]` | `Array.Find` 谓词族 → `heap_unref` | 垃圾槽号 `821768443 = 0x30FB30FB`（两个 UTF-16 `・`）= **字符串内容被当槽号**（类型混淆）。D313 消除了一个来源（Find 按槽遍历接口数组），原复现场景未重跑，债不结 | `XSYS4_DF_FREE_DBG=1 XSYS4_ARR_DBG=1` 抓写入点；判据：能复现该值被写入的指令地址/槽号 |
| `[ARRAY-COPY]` | `Array_Copy_`/`A_COPY` 其余路径 | D313 覆盖四个重载 + `Array.Find` iface 宽度；其余复制路径的 ref/unref 未逐一核对。**double free 已清零**（D542/D544）：`A_REF` 死槽兜底 + string 实参 ref，`RANCE10_SHOT=0` 的深时序也从 14-16 条归零 | 若再出现，按 `XSYS4_DF_DBG=1` 的 `[df] ip/fno` 定位（手法见记忆 D542） |
| `[D119-SPLIT]` | `hll/String.c` `String.Split` | 用"伪堆槽"返回数组，靠调用方约定识别（D497 已证 GetFolderList 这条通路**是**正确约定）；凡依赖它切数据的地方长度都可能错 | 给 `hll_function` 加 `returns_page` 标志，按 AIN lib30 索引重排 String 表 |
| `[LAYER-LEAK]` | `PE_RemoveController` + `EraseLayer`(29666) | **H033 未解决**：AIN `EraseLayer` 的层号与部件实际挂的层错位（D492：AIN 自维护层账本，D481 键不一致 `id[i]≠i` 已 A/B 验证可修）；老活动部件既不被 show=0 也不被释放，按 z 抢点击（D479 硬证据 900000228） | 让 `EraseLayer` 的 ID 落到实际挂部件的层 + `parts_is_visible` 键一致（`XSYS4_VIS_IDX=1` 已验证方向）。判据：`h025clean` 同配方截图无残留文字且 `Game/Battle/*` 不变 |
| `[SAVE-GROUP-LEGACY]` | 继承档（Collection 12813 记录） | D498 修完 boot 假死后遗留三项：a) VM_ERROR 假死机制（见上条）；b) TrophyInfo 的 Id/CardIds 与本地 AIN 不符（206 次 has-no-member，异版 AIN 写出）；c) 全解锁档下标题 id2/3/4 按钮仍 show=0 | b) 对 has-no-member 限流跳过（已做则核对）；c) 定位标题区 `Parts@Show::set` 的 AIN 写入方，验证解锁门控。判据：id2/3/4 在全解锁档下渲染 |
| `[BG-LAYER]` | 剧情推进时背景不切换 | ADV ctrl=4 里任务地图 CG（400/408/409 等 z=4201+）盖住背景件(z=2000)；AIN 在反复开关地图层（`parts_set_show` 路径正常），卡点是**哪一刻该把地图整体收掉** | 抓「第三张背景 CG 生效那一帧」的层操作时序（engineshot 前 space≥1.5s），对照 `SetShowForBackScene`/`SaveBackScene` 家族；判据：旁白说「巨型战舰内部」时画面切到战舰通道 |
| `[VIEWPORT-RESET]` | `video.c` `gfx_reset_framebuffer()` | viewport 重置成窗口尺寸，但绑定的是视图尺寸 FBO；非 1080p 屏不一致 | 改为重置 `config.view_width/height`，确认无调用点依赖"缩到窗口" |
| `[UC-TEXSHADER]` | `render.c` `parts_render_text` | 用 `parts_render_texture` 画字形纹理一个像素都不出（同一纹理走矩形路径正常）。已用精灵路径绕开 | 对比两条路径的 GL 状态（VAO/attrib/blend），或 RenderDoc 抓帧 |
| `[UC-ALPHA]` | `render.c` 用户组件绘制 | `(uint8_t)(X * parts->global.alpha)` 在该点算出 0，hover 底板整块消失，同帧日志 `alpha=255` | 确认 `parts_params.alpha` 类型与写入时机（`parts_update_global_alpha` 是否先跑） |
| `[MENU-INVISIBLE]` | 任务地图菜单打开后整片黑 | 部件实测 `vis=1`、无全屏可见部件、地图撤掉后只剩 clear color（D175 排除被挡） | 不再纠结像素；验收改「点菜单项后看活动是否装载」。判据：`MenuContext` 装载且能触发下一场景 |
| `[D119-MOTION]` | `parts/motion.c` | motion 无调用者：库表只有 `SetMotionData` 族，`AddMotion*` 是死条目；`PE_Noop_SetMotionData` 空桩（Rance10 有 1 处调用 fno 7662） | 确认 Rance10 2D 动画确实不用 motion 后删死条目。判据：某真实淡入 `motion_t` 递增，或删除后全回归无缺 |
| `[HLL-ARITY]` | EXWriter 全族 + FileOperation | 参数顺序错位悖论：静态推演必崩但运行期零崩（AddArrayInt 13 次/轮）。**0 运行期命中（潜伏类）**，D497/D517l 考古结论见存档 | 需游戏内手动存档产生 .gsave，再 `XSYS4_HLL_TRACE=EXWriter` 运行期裁定。冻结到有继承档测试件时再做 |
| `[R_ASSIGN-NULL]` | `src/vm.c` `R_ASSIGN` | 目标页 NULL 时静默跳过并保留栈——是容错不是语义 | 找到产生非法目标引用的上游（通常槽宽错位），源头修掉后改断言 |
| `[D119-LAZY]` | `src/vm.c` `last_ref_*` + `XSYS4_DG_LAZY` | 惰性求值试探留下的全局状态，与正常求值路径并存 | 删全局与开关，确认无调用方依赖。低成本，可顺手做 |
| `[AUTO_PARTY-INPUT]` | `XSYS4_AUTO_PARTY` 后门 | 后门从帧泵重入 `vm_call`，验退出会得到「图层残留」假故障（D190 证明） | 进/出编队一律走真实点击；**后门仅留调用链对照，交付前删除** |
| `[HACK-POC D92]` | `render.c` 帧心跳 | 每帧无条件标脏全量重绘。硬件后端下不是瓶颈（99.7fps），headless 跑测仍慢 | 可选优化：parts 写操作走 `parts_dirty()`，帧心跳只在脏时提交 |

---

**跑测纪律**（方法论，常读）：① 探针限流会骗人——"没有输出"≠"没发生"，读日志前先确认跑测已到目标场景（`until:`/`[act] loaded`）；② 同批函数出现同一整数次数先怀疑 fwatch 限流；③ 点击判据以 `[inp] EndInput clicked=N` 的部件号为准，坐标先用 parts dump 核对；④ 后门路径只用于快速抵达场景，**不能当画面判据**。

**硬编码 3 处**（违反"不依赖绝对路径"）：`src/ffi.c:108` → `/tmp/xsys4_stubs.txt`；脚本里的 `/data/data/com.termux` 检测；`AliceStart.ini` 的 1920×1080。

## C. 长尾（冻结记账）

| 项 | 数量 | 处置 |
|---|---|---|
| `[SYSINFO-STUB]` SystemService 12 条占位桩 | 12 | 已确认不影响流程，冻结 |
| `[HACK-POC]` 标记 | 232 处 | 只加断言与日志不改逻辑；等能跑到结局后集中清算 |
| `[VIEW-CFG]` | 1 | 渲染分辨率写死 1920×1080（`AliceStart.ini`），改平台配置注入 |
| `[D119-FLATFPS]` | 1 | `SetFlatFPSRate` 收了不存，flat 动画速度不生效 |
| `[D119-MIXER]` | 1 | `KiwiSoundEngine` 没有 per-mixer mute 状态 |
| `[DI-FALLBACK]` / `[KEYCODE-PROBE]` | 2 | 输入映射的兜底与探针 |
| `[HLL-L2/L3]` 深度记账 | 121 函数 | 本章 121 个 L0 全通、117 可用 4 桩；L2/L3 有证据的 ≈8%。按 `docs/HLL-L3.md` 8 批记账推进，不再以覆盖率为指标 |

## 已清零（现象 → 根因 → 契约/位置）

（接上表，本节只增不改；全文排查过程见 `archive/TECH_DEBT-全文-20261125.md` 及更早快照）

| 现象 | 根因 | 契约/位置 |
|---|---|---|
| 全日志 268 条 `system.ResumeSave: not implemented (…, 00.asd)` | 睡眠存档（VM 全量快照）的 HLL 外壳没接：D127 只接了 GroupSave 一族，`resume.c` 的 `vm_save_image/vm_load_image` 一直在，只差转发；顺带把声明移出 `vm.h` 的 `VM_PRIVATE` 守卫。**D497 跑测**：`not implemented` 归零（ResumeSave 在章节边界触发，240s 冒烟未走到——但 GroupSave 家族产物齐全、读回干净） | D496 / `hll/system.c`（上游 syscall SYS_RESUME_SAVE 同一对函数） |
| 全日志 10449 条 `Unhandled type: enum#92` + 116 条 `hll_delegate` | 存档序列化三处 switch（写 `add_value_to_gsave`、读 `gsave_to_vm_value`/`json_to_vm_value`）没有 `AIN_ENUM/AIN_ENUM2/AIN_DELEGATE` 的 case，枚举/委托全局每次存档都被写成 unset，读档即丢。**D497 跑测**：写侧 Unhandled=0；同 savedir 二次启动读回 Bad/mismatch/Invalid 全 0（往返判据落实） | D496 / `savedata.c` 三处 case 补齐，按整数往返 |
| 全日志 323 条 `AddConstructProcess: unknown command 19` | FUNC 60(SetCutCGBlend) 与 FUNC 74(SetCutCGAlphaBlend) 逐指令 diff：成员写入完全一致，唯一差异是命令常量 11 vs 19 → cmd 19 与 cmd 11 同字段布局、同实现（带 alpha 混合的等比 cut-CG）。**D497 跑测**：unknown command 归零（含 case 20 同判据） | D496 / `PartsEngine.c` case 19/20；11/19 若有别的差别只能跑测对照 |
| `[QUEST-EVENT-EMPTY]` | 两个根因：① `string_format` 把 `%%` 当格式前缀跳过，`ResolveStringNodeId`(28494) 的 `%%0%dD` 产出 `3D` 而非 `%03D`，编号 `００１` 生不出来；② `Array.Find` 对 `a_type=AIN_ARRAY_STRING` 走整数分支比 heap slot，`００１` 明明在列表里却恒 -1。二者叠加使 KeyBase 变成 `任务数据.<地图>.`（缺编号段），`GetQuestEventList` 查不到事件 → `23486` 提前返回 | **已清零（D202）** |
| `Array.Find` 谓词 unref 越界 SIGSEGV（`s20/s22`） | 元素里是垃圾槽号 `821768443`，而 `heap_unref` 只挡 `slot <= 0`、**没挡上界** → `heap[slot].ref` 越界读 | D241 / `heap.c` 加上界检查 + 限流告警；**`s26` 实测生效**：`heap_unref: slot 821768443 越界（heap_size=110592），忽略`，同配方不再段错误；坏槽来源见 `[BAD-SLOT-REF]` |
| 战斗开始演出 flat 卡在 frame 2/15，战斗永远进不了可操作状态 | `PE_GoFramePartsFlat()` 的**向前定位**分支（`frame_no >= current`）没清 `root_state->stopped`，而 `flat_advance_layer()` 的增量是 `stopped ? 0 : 1` —— `pending_seek_delta` 明明被消费了，帧却原地不动（`is_stop` 是 flat 文件 op=2 的正常语义，停住后必须靠 AIN 调 GoFrame 继续）。附带：这张演出 flat 的 `global.z` 被 AIN 置顶到 `1<<30+1125`，会压住 `开始按钮`（`z=13`），所以演出不播完就点不到任何东西 | D239 / `flat.c` 向前分支补 `stopped=false`。**已验证生效**：`s32` 的 `[flatf] no=900000705 frame=14`（end=15，末帧），修复前是 2 | 
| 選択肢点掉后不进战斗（`[SELECTION-STALL]`） | 仍是点击坐标：`s1` 的 `1668,230/330` 落在 `900000505` 面板 CG；`s2` 改点 `1600,450` 命中 `900000526 → 23486 #2/#3`，确认层 `900000505 → 23489 → 26388 → Game/Battle/* 32` | `logs/live_s2.log`；配方 `click:1055,900` → `click:1600,450` |
| 单局 13720 次 double free | 三个数组浅拷贝桩裸复制引用元素、不给 `heap_ref` | 24 / `array_copy_values()` |
| `this` 变成堆槽 1（struct #0，3 成员） | `fno=0` 不建帧却仍 `set_struct_page()`；WRAP postset 多算一槽 | 26 / 2 |
| 地图装载 RSS 冲 9.5GB → OOM | `Array.Free` 是空桩 + `PushBack` 传槽数被当元素数再 ×2 | — / `arr_want_elems()` |
| 堆槽 4k→557k/118s | 槽号只分配不回收 | — / `heap_free_slot()` |
| `CALLMETHOD: invalid function index -1`（地图对象装载） | `A_REF` 复制接口数组时把 vtable 偏移当对象深拷贝 | 28 / `copy_page()` |
| 同一句柄失效、界面点不动 | 接口元素数组按 1 槽/元素分配，字节码用 `i*2` 索引 | 27 / 三处一致 |
| 开始界面蓝框 + 标签重复 | 按钮是 `TextButton` 内建控件，不是 CG；EX 预览文字层又画一遍 | — / `render.c` + `text_plain` 比对 |
| 任务面板有框没字 | 消息窗口三函数是空桩；去重判据拿 `h==16` 当语义 | — / `PE_SetText` |
| 标题菜单点不动 | 用户组件 `数据` 没写回引擎 → `TextButton@Init` 直接 return | 20 / `PE_SetUserComponentData` |
| 点击随机生效 | 帧心跳缺输入阶段；输入窗口未开时消费了按键脉冲 | 13 / `PE_PumpInput()` |
| 画面"有部件、无变化" | 帧心跳不推进动画时钟 | 12 / `parts_advance_animation()` |
| 结构体数组元素全是 0 | `Array.Alloc` 不构造元素 | 14 / `Array_Alloc_()` |
| 越界读直接杀进程 | `stack_pop_var` / `heap_get_string` 用 `VM_ERROR` | 15 / 21 |
| 切场景后标题整层还在 | 图层号被当部件号；遮挡靠"压栈即盖住" | 18 / 19 |
| 汉字显示方框 | 码表对、字体缺简体字形 | 23 / fontconfig 查 CJK |
| 界面点击被容器抢走 | 命中遍历用插入时刻的 z 快照 | — / `PE_UpdateInputState()` 内排序 |
| 存档写出去读不回 | 泛型 `array` 三处 switch 缺分支；解析器校验不认 `-1` | 29 / 30 |
| 原版 gsave v8 读不了 | 版本集合与 group 前两个 int 未跳过 | 30 / `libsys4` 本地补丁 |
| `PartsEngine.SuspendTexture` 中止 | 函数表里没有 | — / `PartsEngine.c` |
| 卡片正面合成中止 | `Parts_BuildPartsConstructionProcessThread` 等未导出 | — / `construction.c` |
| 页签下标 -1 → 空引用 | `String.GetPart` 差一位（1 基 vs 0 基） | 31 / `String_GetPart()` |
| 部队编制按钮点不中 | 跑测脚本假设窗口固定在 (0,0)，引擎中途重设几何 | — / `run-live.sh` `click()` |
| 点击卡片不进 `OnClickCard`（`[PARTY-CLICK-NOT-REACHED]`） | **不是 VM bug，是测试坐标选错**：一直点的 `(349,157)` 落在顶部图鉴/成就卡上；真正的人物卡 cursor `900001474` 在 `global=(31,420) 208x312`（另一张 `900001476` 在 `(251,420)`），`click=1 show=1`。前几轮据此推出的「UC 派发器不处理 Party」「注册被覆盖」全部是误判 | 点 `(135,576)`；判据 `XSYS4_CALL_TRACE=24300` 有输出 |
| `SetEnableInputProcess` 不能映射成可点击（`[EIP-NOT-CLICKABLE]`，**已实现待跑测**） | 试过又退回：`XSYS4_DBG_EIP=1` 实测 242 次调用里 **238 次 `enable=0`**（活动初始化统一先关一遍），映射到 `parts->clickable` 会把活动文件 `点击許可` 打开的按钮全关掉，整局从 107 活动掉到 27。D496 离线 xref 钉死契约：AIN 侧只写不读 ⇒ 消费方在原版引擎 C++ 输入处理器。**D496 已实现**：flag 挂 struct parts 尾（默认 true）、input.c 对组件类型显式 ∈ {4,7,11} 门控 hover/click（is_hovered 不动、不碰 clickable），`XSYS4_EIP_GATE=0` 回退 | 判据（下次跑测）：D165 场景回归——活动装载 107 个、任务地图可进战斗；输入组件 enable=0 时不响应，clickable 按钮不受影响 |
| 工具链的已知缺口（`[SDK-GAPS]`） | 详见 `xsystem4/docs/SDK.md` 末节。三个可量化项：① **24 个开关没有用途说明**（`xsys4 check --strict` 的返回值就是它）；② 6 个历史跑测脚本（`safe_run*` `storm`）与 `run-headless.sh` 职责重叠，未合并；③ 动作序列不支持读屏决策，只能靠 `until` / `clickunless` | ①看 `tools/switch-desc.txt`，补一行就少一个；②先确认无人引用再删；③真需要时再设计，不要提前造 |
| `Party._Leaders` 判「不空」但看着像没卡（已澄清） | 已澄清：`m_leaders` 是 **7 个元素**（不是 24），`ARRDBG` 实测 `any nr=7 pred=1 fno=22 -> 1` —— 里面确实有 `m_cardId != ""` 的真卡。所以 `CheckNoLeader` 不弹「没有领队」是**正确行为**；`m_org` 空是懒构建，`IsExistPartyAvailable` 走不到它 | 以后别再从这个方向找「为什么进不了编队」 |
| numeral 导出名缺 `Parts_` 前缀（已清零） | 已清零：整套 `SetNumeral*`/`GetNumeral*` 在 AIN 里叫 `Parts_SetNumeral*`，strcmp 一个都不等 —— 以为实现的都是死条目，真被调用的在 595 条未实现清单里。D164 已并列注册正确名 | 以后新增导出必须拿 `libs.txt` 的原文名字核对，不能按 C 函数名猜 |
| 菜单一进就 `IsCheckBoxChecked` 未实现（`[CHECKBOX-UNIMPL]`，已清零） | 复选框状态族全是空桩/TODO，`CommonMenu@SetCheckBoxState` 一读就断。不改 `struct parts`（`save.c` 顺序序列化，插字段会错位存档）→ 用 64 槽旁路表，`parts_get` 新建时清该号旧记录防复用串味 | D174 / `parts.c` `PE_*CheckBox*` |
| 编队/结算场景 `CASTimerManager - 句柄错误` + double free（`[CASTEMER-HANDLE]`、`[RESULT-DOUBLE-FREE]`，已清零） | **根因是 `Array.Alloc` 没构造多维内层数组**：`m1[X]` 取到 0 = GLOBAL_PAGE，`m1[X][Y]=index` 覆写 `global[14]`（CASTimerManager 单例）。D106 早在 variable_initval 侧见过同一形状 | D177 / `Array.c:Array_Alloc_` 复用 `alloc_array(rank, dims, …)`；默认开启，`XSYS4_ARR_MULTIDIM=0` 回退 |
| `SceneQuestMap@AutoSave` 撞 `PartsEngine.SaveThumbnail` 未实现（已清零） | 它是库表里的独立导出（libs.txt:438），不是 `PartsFunc` 的 func_id；`PE_save_thumbnail()` 本来就有实现，只差注册 | D177 / `PartsEngine.c` `HLL_EXPORT(SaveThumbnail, …)` |
| 导出名与 AIN 库表系统性对不上（`[HLL-NAME-DRIFT]`） | **同 numeral 一类，但面更广。** 自查：把 `HLL_EXPORT` 的名字与 `ain dump -l` 的成员名求差集，3194 个注册名里 2077 个在库表里找不到同名。抽样确认是真的：`AnteaterADVLogList` 库里叫 `AddNewLine`，我们注册成 `ADVLogList_AddNewLine` —— 无前缀的库名当成了符号前缀 | 按库逐个核对：`ain dump -l` 的 `--- LibName ---` 分段就是命名空间，符号名**不带**库名前缀。判据：某库的未实现条数从 N 降到 0，且该库功能真的生效 |
| `Parts@Release` 213 次失败（部件号超范围） | `PE_GetFreeNumber` 沿用 **Rance 01** 的 `1000001000`，而兰斯10 的 AIN 校验 `1～999999999` → `Ｐ＿削除` 每次拒绝删除，部件残留 | `PE_GetFreeNumber()` 默认基址改 `900000000`（D161，A/B 报错 213→0、两条路径零回归） |
| 编队界面被全屏「新成就」效果盖住（`[PARTY-TROPHY-MODAL]`） | `Array.Where` 桩**忽略谓词**、原样返回整份数组 → `CompletedTrophy@GetNewCompleted()` 变成"全部成就" → 每个成就开一个模态 | `Array_Where_()`（D158 真实现谓词过滤） |
| 图鉴列表空白 / `TrophyCardSet@GetList` 拿空 `this`（`[TROPHY-VTABLE]`） | 同一根因：40+ 个模态各取一次卡列表；**不是** vtable 坏 | 同上 |
| 委托帧少一格 → `Invalid page index (type=1)` → core | 空引用调用降级只弹不压，调用点后的 `POP` 吃掉调用者一格 | 32 / `method_call()`（D154 补 `-1` 返回值） |
| `Tab10` 被当成 `Tab1`（`m_btn[9]` 永不初始化） | 两参 `GetPart` 被实现成「取 1 字符」 | 31 / `String_GetPart()` |
| 信息对话框点不动（`[DIALOG-STUCK]`） | **不再复现，非独立 bug。** 分两步修的：D142/D143（消息窗口三函数是空桩 + 去重判据吞正文）、D149（跑测点击落在别的窗口上）。判据：点 `960,540` → `Game/Party/SceneParty` 装载（`logs/live_dlg1.log:10292`） | — / `PE_SetText` + `run-live.sh` `click()` |
| 自动存档缩略图写不进目录（`[THUMBNAIL-SAVE]`） | D177 后走到 `SceneQuestMap@AutoSave`，`PE_save_thumbnail` 报 `Failed to open logs/savedir/<tag>/SaveData/Thumb9999.qnt: No such file or directory`；只是 warning，不阻断流程 | 确认 AIN 传入的存档目录是否已建；判据：该 warning 消失且 qnt 文件生成 |
| `OnClickCard` 拿到空 cardId、加卡链路看着像断了（`[AUTO-CLICK-EARLY]`，已清零） | **不是 VM bug，是后门时序**：`AUTO_CARD_CLICK` 固定 12000ms 把 `vm_call` 重入插进 `Activity@Load` 缝隙，此时 `OrganizationCardView` 未装载、`PartyCardGroup.m_cards nr=0`；日志里 `Init / InitCardView / CreateLoadingQueue` 全在点击之后 | 触发改成「最后一次 `InitCardView` 后 1500ms」（D179 / `vm.c`）。修复后 cardId 有真值、`l7` 是有效 PlayerCard 页、调用栈回到 `WaitForClick` 帧泵 |
| `AddCardToFormations`(24317) 不命中（`[PARTY-ADD-CARD-UNVERIFIED]`，已清零） | **不是数据缺失**：开局有卡的组织都已编入编队，单次点击只走 Remove；未编入的组织卡片列表为空。用游戏自己的逻辑造状态即可 | D180 / `XSYS4_AUTO_CARD_REPEAT=2`：第一击 24315 移除 → `fIndex` 0→-1 → 第二击 `FindEmptyIndex` + 24317。判据 `err=0` 且两击都有日志 |
| 连点后 349 层递归、栈溢出 core（`[AUTO-CLICK-RECURSE]`，已清零） | 把 `acc_done = true` 从 `vm_call` **前**移到之后，失去防重入屏障；`vm_call` 内的 `WaitForClick` 帧泵看到条件仍满足就再点一次 | `acc_in_call` 闸门 + 最后一击在 `vm_call` 前封门（D180 / `vm.c`）。判据：`click` 行数等于 `AUTO_CARD_REPEAT`，无「段错误/core dumped」 |
| Xvfb 上 SDL 窗口「运行中从 X 树消失」（已澄清） | **不是引擎/SDL 问题**：外部每秒 X 树采样显示窗口一直存在到跑测结束；`click()` 看到 `0 children` / `window:1135`(root) 是因为那些点击发生在游戏进程 timeout **之后** | D181 / `run-live.sh` 序列时序；判据 `XSYS4_CLICK_DBG=1` 下两次点击均为 `ptr=... window:2097204` + `2 children` |
| 序列点击被推到 timeout 后、必须给 120 秒（`[SEQ-CLICK-TIMEOUT]`，已清零） | `AUTO_MAP` 路径仍跑满 8 次无效右键标题循环（`SceneTitle` 永不出现），序列每步 ffmpeg 截图各等满 6 秒超时 | `AUTO_MAP` 时跳过右键循环、逐步截图默认关（`RANCE10_STEP_SHOT=1` 开回）（D182 / `run-live.sh`）；判据 SECS=55 两击闭环且默认路径 `SEQ_LAST` 不变 |
| 编成界面卡片正面无立绘（`[CARD-CG-COMPOSITE]`，已清零） | 合成链四处断点：776 空桩、`cmd=29` 被当 unknown、`ArrayString` 元素为 0、合成类部件 alpha=0 | D183/D184/D188 / `PartsEngine.c`、`construction.c`、`Array.c`、`parts.c` |
| `Array.Alloc` 引用型元素清 0、CG 名恒空（`[ARR-UNSET]`，已清零） | 0 是堆槽 0（全局页），AIN 对该槽的写入被静默丢弃 → `Invalid CG name` 113 条 | D188 / `Array.c` 默认翻正，`XSYS4_ARR_UNSET_FIX=0` 回退 |
| 编队界面「戻る／決定」点不动、退出后整屏黑（已清零） | **右键消息引擎从未发送**：`SceneStack@RegisterEvent` 注册 `AFL_Parts_AddWholeMouseRClickEvent`，而 AIN 的 `CallDelegateMouseClick` 靠消息第三变量 KeyCode 挑 delegate 列表（1→this[7] 左键、2→this[8] 右键）。引擎只发左键 | D191 / `parts/input.c` + `input.c` `mouse_rclick_pulse`；判据 `SceneParty@OnRClick(24290)` 命中 |
| 退回地图后 `cover_layer` 卡在 2、ctrl 0/1 全被滤掉（已清零） | `ctrl_stack.opaque[]` 只增不减，只在 `RemoveController` 里清；「编队层曾不透明」永久成立 | D190 / `parts.c` `parts_update_cover_layer` 每帧 `memset` |
| `[BATTLE-STALL]` 点技能卡不掉血（**已清零，D439**） | **不是引擎缺派发，是两个独立问题叠加**：① 坐标 —— 技能卡锚点在 `x=740/960, y≈884`，历史上一直在点 `(1102,871)`，既偏右又高 13px，落在右下角 `900000191`（903×507 面板）上，所以 `[pev] 没有匹配的按钮对象`；② 误解 —— 「`m9` 空委托」曾被认为是根因，实际 `AIN_DELEGATE` 初值就是 `nr_vars=0` 的空委托页（`page.c` default_value，D112），`foreach` 0 次是正确行为 | D435 定位坐标（抓帧量锚点，不猜）；D436 补 `SetAlphaBlendText`(cmd 23) 让技能名文字出得来。**判据达成**：`chain1` 点 `(740,900)` 卡 + `(691,832)` 技能格 → `24897 OnClickSkill` → `CreateEndTask(lambda 36936)` → `24898 RunSelectedSkill` → `27558 UseSelectionSkill`(扣 AP) → `26752 RecentUsedSkill@Set` → `28327 IsExist(effects,56)` → **`24839 DamageEffect@RunEffect`** → `24906 ProcessPlayerAction` → `24955 CheckEndBattle`，**敌 HP 9000 → 8152、AP 5 → 0** ；`chain2` 再验一步：**连续两次出手后 `CheckEndBattle` 返回真、`RunSelectedSkill` 直接 return、活动全部卸载、画面切到战后场景、ERROR 0** —— 整场战斗可以打完并退出 |
| `[DEAD-EXPORT]` 导出名注册在错的库（**已清零，D444**） | `HLL_TODO_EXPORT` 区分不了「真没写」和「写了但注册错库」。这一族的典型：`mixer.c` 早就有 `mixer_get_numof/name/volume/mute` 全族，`SystemService.c` 也照 `ref` 出参的形状包了一层，但那 7 个导出注册在 `SystemService` 库里，而 AIN 把它们声明在 `KiwiSoundEngine` 库（`--dump-hll` 可见 `GetMixerName args=2 ret=47(AIN_BOOL)`）⇒ 运行时恒报未实现。另外 `KiwiSoundEngine.GetMixerMute` 原来是**写死 `*mute=false; return false`** 的假实现，注释说「引擎里没有逐混音器的静音状态」，可 `mixer_get_mute` 一直都在 | 判据：`--dump-hll` 拿到 AIN 声明，与各 `.c` 的 `HLL_LIBRARY`/`HLL_*EXPORT*` 交叉比对，「本库没导出、别处有同名」即为死条目。本次扫出 8 条（7 混音器 + `SystemService.GetOSInfo`）。**实测：启动时未实现导出 347 → 339，目标告警全消；全流程（地图/编成/战斗）软桩命中仍为 0** |
| ADV 背景纯黑（已清零） | `PartsEngine.UpdateComponent`(f12) 是 AIN 每帧主更新入口却为空桩；真正调 `PE_Update` 的导出注册在库表不存在的 `Update` 名上 | D203 / `PartsEngine.c` |
| 剧情消息恒空、`AddMessageText` 0 次（`[MSG-TEXT-EMPTY]`，已清零） | ① AIN v12 无 `MSGF` 段，`ain_open_conv` 的 `xcalloc` 留 `msgf=0`（NULL function），`_MSG` 三参数被吞；② `AnteaterADVLogList.AddText(Text,WindowName)` 两参数皆 `AIN_STRING` 按值，库表却绑 `struct string**` ref 实现，`string_append` 收到 0x100000800000008 而 core | D204 / `hacks.c:resolve_v12_msgf()`（按名解析裸 `message`/3 → Rance10 fno 6100，默认开、`XSYS4_MSGF_FIX=0` 回退）+ `AnteaterADVEngine.c:_PreLink` 的 `AddText` by-value 适配 |
| `PartsEngine.GetActiveParts` 恒返回 0 的桩（已清零，D309） | 它是 AIN `parts::detail::GetActivePartsType`(8308) 的输入：返回 0 ⇒ 类型 **-1** ⇒ `parts::IsInputPartsActive`(7243) 恒假。D202 注释「点击推进仍由 GetClickNumber 负责」不成立。现按原义返回「光标指向的部件」（本帧悬停消费顺序里第一个命中的），`XSYS4_ACTIVE_PARTS=0` 可回退 | 判据：`s185` 12 屏 ADV 回归通过（1/2/3 行、名牌、立绘都正常）；注：开场回想对话的「過後查看」不走这条分支（8308/7243 实测 0 次），仍挂在 `[TEXTBUTTON-CLICK]` |
| `[ADV-FACE-CLIP]` 立绘「溢出金框」（已澄清，**非缺陷**） | 把名牌底图 `448x102` 转存出来看（`s134`）：金框内部是**不透明的深蓝底**，而 `Face` 的 CG `名卡／脸` 是 145x85、EX 里 `拡大縮小=(1.0,1.0)`，本来就比内圈宽十几个像素，且它的 alpha 在四边为 0（只在人像轮廓内不透明）⇒ **原版画出来就是这个样子**，人脸压在框上是美工设计。曾怀疑需要 alpha 裁剪，但 AIN 全程没调 `SetPartsAlphaClipperPartsNumber`（`[clip]` 计数 0）、EX 的 `α剪切器ー` 全空、`クリップ領域` 全 0，是自洽的 | 无需修复；若日后要改观感，只能按父件 alpha 反向遮罩（着色器目前只支持正向乘），不划算 |
| `[ADV-MSGWIN-TALK]` 说话态首行只出「半个字」（已清零） | 反汇编不出来的其实是**算式少了一项**：`文本エリア.y` 给的是「正文首行**顶边**距窗口顶」，而文本件的 `origin_offset.y` 本身已是 `-字形高`（mode 7 底对齐），两者同时生效 → 正文被抬高整整一个字号。`s131` 在**提交绘制点**打印 `pr.y=857`（`posy=1080 offy=-39 areay=-184`），而应有位置是 `panel_top(663) + 233 = 896`；于是正文上半 29px 被名牌（底边 886）盖住，屏幕上只剩最下约 10 行墨迹 | D306 / `activity.c` 的 `PE_SetTextArea` 调用处补 `+= font_size`（`XSYS4_MSGWIN_TEXT_BASELINE=0` 回退）；判据：`s132` 的 `[txtd] pr=(470,896)`、画面「嗯……」完整；`s133` 12 屏巡检含 1/2/3 行段落全部正常 |
| `[ADV-TEXT-RENDER]` 剧情正文 / 消息框不出（已清零） | 两处真因：① EX「座標を率として認識する=1」从未实现，`座標=(0,1,1)` 被 `(int)` 当像素 → 正文画在 `(0,-15)` 屏幕外（D216）；② 消息窗口 `种类別情报` 的 `字体尺寸=39`/字色/字距/行距没读、底板 `ＣＧ名` 被 `type==ACT_COMP_CG` 门限挡掉（D217）。`parts_state` 是 union，CG 与 TEXT 不能共存 → 底板改用独立 CG 部件承载 | D216/D217 / `activity.c`；判据：默认零开关真实流程 `logs/live_d217full.log`、`/tmp/d217full_16_wait.png` 出现背景 CG + 消息框 + 名牌 + 正文 |
| `AUTO_MAP` 路径 ADV 全黑、底板「一像素没画」（已澄清） | **不是渲染 bug**：`XSYS4_AUTO_MAP=1` 直调 `RunGameChapter1`，跳过了背景层初始化；半透明黑底板叠在纯黑背景上自然看不出。同一份代码走真实流程时背景 CG / 底板 / 名牌 / 正文全部出图，`[frame]` 探针也证实底板进了 `parts_render` 且准入全过 | 渲染验收一律用默认零开关真实流程；后门路径只用于快速抵达场景，**不能当画面判据**（见 `docs/GUIDE/01-evidence.md`）。`s3/s4/s5` 补证：自建序列缺 `960,540` 剧情推进链 + 每 tag 独立 `savedir`，连 `ReplayMemoDialog` 都不装载（`s5` 用 `until` 等 90s 也没有；`EndInput` 0 次、`Game/Battle` 0），末尾帧自然拿不到 |
| H025「战斗画面回想 / ADV 文字残留」（已澄清） | **不是旧层泄漏**：装载入口 1136-1140 行本就有同名替换 → `activity_release()` 逐个 `PE_ReleaseParts`；`[txtr]` 254 条是全程采样而非末帧快照；D225 同帧快照 `vis=1 by ctrl {7: 262}` 更直接证明只有当前战斗层可见、ADV 的 ctrl=3 全 `vis=0`。那些文字是**当前层内 ADV 消息窗口未及时卸载** | 观感项，不影响第一章链路与可玩 |
| 回想对话框/回合场景「不结束」（**H044 已结案：装置问题**） | 不是引擎 bug：点击链整条通（`EndInput clicked=…` → `CallFunctionMouseClick`(7942) → `SceneReplayMemoDialog@<lambda>`(36563) → `SceneStack@Exit`(29658)），`IsFinish` 实测 0→1。真因是**点击坐标高了 37px**：`(1055,843)` 命中 862x226 的面板 CG 而非按钮；按钮命中盒是 `(984,880) 196x40`，改点 `(1055,900)` 后三次全中 | 已结案；配方统一用 `click:1055,900` |
| 第二次点击进战斗后全屏变黑（**已清零 D232**） | cover 地板判定把「子时间线容器关键帧的 alpha=255」当成真的画出了像素，而那张 1920x1080 演出 flat 在最后一帧所有子层都超范围或 a=0；于是 `cover=8` 把 ctrl<8 的 83 个 UI 部件全滤掉 → 全黑 | D232 / `flat_layer_paint_alpha()` 容器不贡献 alpha、只递归子层；判据 `XSYS4_NO_LAYER_COVER=1` A/B：10579B（黑）→ 2157158B（有画面） |
| 回合切换偶发 SIGSEGV（`heap_unref(slot)` 越界，**已清零 D227**） | `Array.Find(ref array<string>, 谓词)` 走 HLL→AIN 回调时把元素**副本**交给被调帧，按值参数是「所有权转移」，被调帧 `S_EQUALE` 用完 unref 就吞掉了数组那份引用 → 悬空字符串 | D227 / `vm.c` `vm_call_hll_closure()` 对按值且拥有引用的实参补 `heap_ref`；判据 core 栈消失 + 基线 `d227` 四数同 `d224` |
| 合成点击"点了没反应" + 动画慢 30 倍造成的假死（**已清零 D233/D236/D237**） | 三件事：① 合成点击的 press+release 落在同一次事件泵里，AIN 轮询 `IsDown` 永远是 0（`CASClick` 是边沿检测）；② 帧泵按「每 4096 条指令」触发，可指令稀疏的等待循环 4 秒才泵一次 → 76 帧演出跑 40 秒；③ `PE_IsPartsFlatEnd()` 未装载时返回 true =「一创建就播完」 | D233 / `input.c`「先被看见再抬起」；D236 / `vm.c` 帧泵改按墙钟；D237 / `flat.c` 未装载返回 false |
| 效果音 `[系统／战斗插入敌方行动]` 加载失败（资源缺失） | `e2e` 日志 5 次 `警告 效果音[系统／战斗插入敌方行动]加载失败`，对应 5 个 `EnemyActionIconBase:0..3` 装载；是 AIN 自己的 GBK 警告，不是引擎错误，不影响画面 / 逻辑 | 补该 SE 资源或确认 asset 查找路径；属音效打磨 |
| **数字 / 计量部件整条 CG 被当一张图画出**（`Round` 显示成 `0123456789` 重叠） | ① EX 类型名带 `パーツ` 后缀（`数字パーツ` 或 `横向计量パーツ`），`component_type_from_name()` 只认短名 → 未知类型回退成 CG；② 数字/计量负载（`幅リスト/数值/字间距`、`分子/分母`）从未解析 | `activity.c`：通用后缀兜底 + `get_float()` + 数字走 **COMBINED** 的 `PE_SetNumeralLinkedCGNumberWidthWidthList`（不是 SEPARATE 的 `SetNumeralCG`）/ 计量走 `PE_SetHGaugeCG`+`Rate`。判据 `s13` 引擎自截图：`Round 1 / 10` + 红蓝 HP 条（`Gauge (1055,597) 841x82`）出图；`Hp` 的 99999 在右边缘 `(1895,628)`，可能被 `Name` 遮挡，属观感 |
| 「长时间等待后整屏变黑」（D224 已清零） | **不是等输入淡出、也不是渲染准入或重绘问题**：`h025long` 的 390 字节末帧是抓屏空图（与纯黑 Xvfb 对照图 md5 一致），据此做的像素差结论无效。同帧 CG 绘制日志显示黑屏期 `since_last=17313` 次绘制、`mul` / `scale` 全正常，最后一次绘制是 `no=900000613` 全屏淡出遮罩（2x2 纹理 × `scale=(960,540)`、`a=255`、`z=INT_MAX`）。**真因是 D188 兜底修复**：`PE_SetAlpha()` 把 `PARTS_CONSTRUCTION_PROCESS` 的 `alpha<=0` 无条件抬回 255，误把 AIN 用来隐藏遮罩的 0 抬成不透明 | 已修：`parts.c` 收窄为 `common.w>=8 && h>=8` 才提升，`XSYS4_NO_CP_ALPHA_FIX=1` 可整体回退。判据 `h037fix` 引擎自截图 10579B→1207952B 出战斗 UI、基线 `d224` 四数一致；卡片号段 alpha 分布前后不变 |
| 任务选择/战果画面 `AdmiralView02` 装载循环 ×964（`[ADVQUEST-LOOP]`） | `global[268]`（Admiral 注册表，泛型 array + struc=982）的 `global[268][i].Init(...)` 编译为 `REF;PUSH fno;args;CALLMETHOD`——栈上只有元素值(-1)，CALLMETHOD 拿不到写回地址；D155 幽灵补建让 Init 在复用幽灵页「成功」但元素永 -1 → 查重失效无限重登録 → 「差异武将」=全员。**修复**：REF 解引用 ARRAY_PAGE 且 `array.struct_type>=0` 且元素==-1 → `alloc_struct` 就地写回。验收 d797：null=0、真对象=128、装载 27 次收敛、`[hang]=0` | D520c / `src/vm.c` REF 指令 |
| TurnStart 场景退出后上一层栈不接续（`[TURNSTART-OK]`） | d778 实证全链通：点 (724,726) → lambda 36647 → FadeOut → Exit×2 → m7=1 → Join 退出。D397 时代「Exit×2 不退」是配方预算不足的误读；AUTO_CALL 直跳绕过启动流是跑测配方假象 | D518 / 场景退出链无需修复，主线改攻完整主流程端到端 |
| `[flat] render` 探针每号一次的坐标快照误导（`[POS-SEMANTICS]`） | 把容器滑入动画**第一帧**当成稳态值，D193–D199 三种坐标模型全部源于该错误快照，均无必要。默认模型稳态坐标本来就是对的 | D199 / 探针改每号最多 8 次；真因（nr_libraries=0）已由 D200 解决 |
| 回想对话「過後查看」点不动（`[TEXTBUTTON-CLICK]`） | 「部件被点中」≠「按钮被按下」：委托存在 AIN `Parts.m7`/`TextButton.m5`，派发者零 AIN 调用点 ⇒ 引擎回调。修法 `vm_request_parts_click()` + 帧泵 `vm_pump_parts_click()` | D337 / `src/vm.c` 注释有完整证据链 |
| 战斗演出 flat 卡 frame 2/15 后点不到按钮的后续：`PartsMotionTask` 对 900000439 不生效（`[BATTLE-FLAT-CLOCK]`） | 证伪：`[switch] no=496` 出现 70 次 case 3（SetAlpha），val=0/1/17 各落 SetX/Y/ZRot，motion 派发链完整。D283 的误读是同一号在不同活动下的记录混读 | D285 / 已关闭；`ain_at swno:<n>` 子命令 |
| 标题按钮外观（球径 2 倍/金环偏移/文字偏位，`[TITLE-BTN-RENDER]`） | ① shader 只把 bot_left/top_right 当 discard 掩码 → TALT 子区域被整图压进 quad；② 200x200 EX 预览 flat 挂在 196x40 命中框下画中心偏 80px。修：真子区域采样 + 命中框中心对齐 + label 改 flat 后补画 | d498final / `parts.f.glsl` + `parts_render_flat`；`XSYS4_TITLE_UI_FIX=0` 回退 |
| 战斗点击送达 701 但执行链 0 次（`[HITTEST-ALPHA]`） | 已拆解：点击正确送达 AIN 整屏接收器 900000701；旧「幽灵层」证伪。剩余执行链问题由 D435/D439 定位为坐标误解后清零 | D290/D439 / 见 `[BATTLE-STALL]` 清偿记录 |
| 技能卡 alpha 停在 0（`[SKILLCARD-ALPHA]`） | 三层误判：motion 正常（timeRatio 0.75→191 与实测吻合）、「alpha=0」是全局 dump 读错归属、真正干扰是号复用+运行时挂父（探针补 `par=`） | D285 / `parts.c:2263` |
| 大批 HLL「返回 0 的桩」（`[ZERO-STUB]`） | d662 全量 trace 扫 16 库：真实路径被调用的桩 = 0。运行期热缺口在当前可达场景 = 0 | D517l / `tools/offline/hll_hotness.py` 工作队列法 |
| 空引用/无效 this 调用降级（`[NULL-IFACE-CALL]`） | `obj==-1` 全局现象的根因 = **元素位构造语义缺失**（REF 不写回）：`global[268][i].Init` 这类调用拿不到写回地址。D520c REF 修复后 `[nullcall]` 降为 0 次 | D520c / `src/vm.c` REF；`XSYS4_STRICT_REF` 见 B 组 `[STRUCT-LAYOUT]` |
| 开场脚本 53 条 MSG 后不进战斗（`[ADV-BATTLE-ENTRY]`） | D206 改判：`CreateSelection` 里 `Array.Empty(this.m3)` 为真 → DebugForceExit 直接返回（事件列表空，三 getter 全空）。D209 补 MainEXFile/AFAFactory 后真实流程自然跑通 `Game/Battle` | D206/D209、H023 已清偿（D214/D215） |
| 「引擎缺 FunctionSet 派发分支」（`[FUNCSET-CLICK]`） | 误判：点击消息运输层整条在 AIN 内部（`UpdateMessage` → `CallFunctionMouseClick` → DG_CALLBEGIN），引擎只需带上正确部件号——已经在做 | D433 / 无需实现 |
| 编队界面被「新成就」模态盖住 + 图鉴列表空 | `Array.Where` 桩忽略谓词原样返回 → `GetNewCompleted()` 变全部成就 | D158 / `Array_Where_()` |
| 编队/结算 `CASTimerManager 句柄错误` + double free | `Array.Alloc` 没构造多维内层数组：`m1[X]` 取到 0 = GLOBAL_PAGE，覆写 global[14] | D177 / `Array.c:Array_Alloc_` 复用 `alloc_array` |
| 地图 RSS 冲 9.5GB → OOM | `Array.Free` 空桩 + `PushBack` 传槽数当元素数再 ×2 | `arr_want_elems()` |
| 继承档 boot 挂起 >240s（`[BIG-SAVE-BOOT-HANG]` 主体） | group 校验失配的 VM_ERROR 假死（「病态复杂度」假设被推翻）：文件 group=`コレクション` vs 引擎要 `收藏` → VM_ERROR 既不打印不退出。修复：失配降 WARNING 放行 + 空/无效名字 global 跳过；12813 记录全速物化 | D498 / `savedata.c`；遗留三项见 B 组 `[SAVE-GROUP-LEGACY]` |
| 设置菜单交互全链（`[MENU-CLICK]`：渲染/页签/checkbox/存盘/读回/全屏生效链/滑块/UC OnCheckEvent） | D517 系列收口：帧骨架 Begin(2789 推送)→End(2793 轮询)，死循环根因=点击翻转落 End 后被 Begin 推回，修复=click_pending 门；UC 驱动是原版 C++ 引擎职责 → `vm_request_uc_fire`+帧泵派发 FunctionSet.m36 委托 | D515c–D517t、D516i / 全文 archive/TECH_DEBT-MENU-CLICK-全文-20261124.md |
| 战斗技能卡点不中（`[BATTLE-UI-BLANK]` 余项 / CH1-CLEAR ②） | 置顶整屏接收器 `900001000`（`gz=1<<30+1125`、`ck=0`、`di=818`）截胡全部点击（21/21），下方 `LargeSkillButton 900000799`（`ck=1`）一次都拿不到。**修法（D538）**：光标下有 ck=1 部件时，ck=0 的件在 hover 与捕获上**成对让位**（`XSYS4_CLICK_PREFER=0` 回退）。判据：`CLICKED parts=900000799`、`SmallSkillButtonAtk`/`SkillPanelButton` 装载生效 | D538 / `src/parts/input.c` |
| 点击只中第一次、之后全静默（`[CLICK-FLAKY]`） | `prev_clicking` 只在 `parts_began_click`（AIN 开输入窗口）时更新；AIN 在 `WaitForClick` 自旋里不开窗口（70s 仅 6 次 EndInput）→ prev 冻结为 0 → 释放沿 `prev && !cur` 永不成立。**修法（D537）**：`prev` 跟随真实按下/抬起（`XSYS4_PREV_ALWAYS=0` 回退）。判据：6 次点击 `clicked=8`、`GetClickNumber` 命中 3 次（原 1 次） | D537 / `src/parts/input.c` |
| 任务选择编队/领卡链从未验证（`[QUEST-SELECT-PARTY]`） | debut1-6 取证：旧配方（AUTO_MAP+skip）确实从不走 `OnClickParty`；真实流程全链打通（标题→剧情→地图→选择卡 OnClick 23559→23486→23489→战斗），debut5 未中是时序问题非缺口。领卡链（23929/26394/24300）仍 0 命中——首战用初始编队，入口在后续任务（转 B 组 `[QUEST-SELECT-PARTY-2]` 记账） | D522 / 全文 `archive/TECH_DEBT-全文-20261125.md` |
| 战斗技能选择器整层点不到（`[BATTLE-LAYER-SWITCH]`） | 层 id/idx 语义无误（`id15→idx7`、`id7→idx3`）；面板装到 ctrl=3，而 `SceneBattle@Run` 每帧 `isActionAvailable→SetControlEnable(1)` 把 active 刷回 7，D498 的 active 过滤于是滤掉整个选择器层。**修法（D543）**：输入层过滤改 `visible`（`idx >= parts_cover_layer`，与渲染同一份判据）；`XSYS4_INPUT_LAYER_FILTER=active` 回退。判据：`CLICKED parts=900000344` → `GetClickNumber -> 900000344` → `RunSelectedSkill(24898)` 执行 | D543 / `src/parts/input.c` |
| `UniqueArray<string>@Find` 重复 unref（`[ARRAY-COPY]` 的 double free 主体） | `[df]` 实证同一槽先在 Find 的 lambda RETURN（fno 37631）释放、再由 FindInsertPos（fno 37632）释放：`function_call` 只对 `AIN_REF_TYPE` 做 `heap_ref`，string 实参按「所有权转移」，调用方（数组元素/lambda 捕获槽）的引用被一起放掉。**修法（D544）**：string 实参加 ref（`XSYS4_CALL_ARG_STR_REF=0` 回退）。判据：smoke quick 0 条；`RANCE10_SHOT=0` 深时序也从 14-16 条归零 | D544 / `src/vm.c:function_call` |
| 战斗操作键（ButtonTurnEnd/Deffence/Party/CardType）点不动（`[BATTLE-FULL-RUN]` 的触发缺口） | 它们是 `ActivityButton`（`m4`=部件号、`m6`=点击委托），命中盒 0x0、被框架件盖住；而 `vm_pump_parts_click` 只派发 `Parts`/`TextButton`/`LargeSkillButton`，它落到 Parts 分支 → 静默吞掉。**修法（D548）**：加 B2 组按 `m4` 精确匹配 + 派发 `m6` 委托（`vm_call(dg[1], dg[0])`）。判据：`[pev] ActivityButton slot=… -> dg fun=36998` → `ProcessPostPlayerTurn=1` | D548 / `src/vm.c` `vm_pump_parts_click` |
