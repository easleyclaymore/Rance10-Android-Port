# SDL3 旧名兼容层迁移计划

`meson.build` 默认已使用标准 SDL3 名称；`sdl_old_names=true` 只作为 A/B 回退开关，
可临时重新打开 SDL2 旧名兼容层（`-DSDL_ENABLE_OLD_NAMES`）。兼容层只作为
迁移脚手架，**不作为长期 API**；标准路径是默认路径。

## 开关

```sh
# 默认：标准 SDL3 名称
meson setup build

# 回退/对照：重新打开旧名兼容层
meson setup build-sdl3-oldnames -Dsdl_old_names=true

# 迁移验证：显式关闭旧名（与默认相同）
meson setup build-sdl3-migrate -Dsdl_old_names=false
ninja -C build-sdl3-migrate
```

`meson_options.txt` 的 `sdl_old_names` 只影响 `-DSDL_ENABLE_OLD_NAMES`；
`src/sdl3_compat.h` 只保留 SDL3 不再隐式提供的标准头（math/stdlib/ctype 等），
不要往兼容头里继续补旧 API 宏。

## 分批策略

按模块分批关闭旧名，每批只改该批文件，禁止跨批大改：

| 批次 | 范围 | 重点 |
|---|---|---|
| 0 | 基线 | `sdl_old_names=true`，Release 构建与回归全绿 |
| 1 | 窗口/输入/音频 | `video.c`、`input.c`、`audio*.c`、`icon.c`、`screenshot.c` |
| 2 | 渲染/纹理 | `draw.c`、`sprite.c`、`gfx_vk.c`、`3d/renderer.c`、`dungeon/renderer.c` |
| 3 | 媒体/parts | `movie_*`、`parts/motion.c`、`parts/preview3d.c`、`parts/input.c` |
| 4 | HLL 适配层 | `hll/*.c` 中剩余的 SDL 旧名 |
| 5 | 收尾 | 全量 `-Dsdl_old_names=false`，默认改 false，清理兼容头中的旧名说明 |

当前粗略统计：约 **174 处** SDL 旧名调用，分布在 **29 个文件**；以编译器
在 `sdl_old_names=false` 下的报错为准，不靠手工 grep 作为完成判据。

## 每批回归矩阵

每批都必须先编译，再跑以下跑测（日志判据优先）：

```sh
# 1) 启动与标题
tools/run/run-headless.sh mig-title 60 /tmp/mig-title.png

# 2) 第一章地图
XSYS4_AUTO_MAP=1 tools/run/run-headless.sh mig-map 60 /tmp/mig-map.png

# 3) 真实流程：标题 -> 第一章 ADV -> QuestMapSelectionButton
tools/run/run-headless.sh mig-flow 180 /tmp/mig-flow.png

# 4) 已能进入战斗时：战斗活动装载 / StartRound
tools/run/run-headless.sh mig-battle 200 /tmp/mig-battle.png
```

判据：
- `ERROR=0`
- `malloc/core` 崩溃为 0
- 关键活动装载数不减少（标题 13、QuestMapSelectionButton、Game/Battle 32）
- `BattleApSphere:0..5` 仍能装载
- 任何一批失败，只回退该批代码，不把 `sdl_old_names` 默认值改回去

## 合并规则

- 每批独立提交，提交信息写 `sdl3-migrate(batch N): ...`
- 不混入游戏语义/渲染修复
- 默认值已改为 `sdl_old_names=false`；`true` 只作为 A/B 回退
- 迁移完成记录和回归矩阵已写入本文「当前状态」
- 若某批需要临时兼容旧名，必须在代码旁写明理由和删除条件，不能静默保留

## 当前状态（2026-12-09）

- `sdl_old_names=false` 已能完整构建（`meson setup /tmp/sdl3-mig-off -Dsdl_old_names=false` + `ninja`）
- 已完成标准名替换的文件：`src/input.c`、`src/video.c`、`src/movie_ffmpeg.c`、
  `src/movie_plmpeg.c`、`src/parts/parts.c`、`src/hll/vmAnime.c`、`src/hll/vmSprite.c`、
  `src/hll/vmTimer.c`
- 回归：`migoff` 标题→`SceneQuestMap` 通过，`SceneQuestMap=1`、`ERROR=0`、`malloc/core=0`
- `meson_options.txt` 默认已改为 `false`；`sdl_old_names=true` 仍保留为 A/B 回退开关
