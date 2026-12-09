#!/bin/bash
# run-headless.sh <tag> [seconds] [shot_path]
#
# 在**独立 Xvfb** 里跑引擎，并把 DISPLAY 指过去，再复用 run-live.sh 的
# 完整点击序列（网络确认 OK → 右键进标题 → RANCE10_LIVE_SEQ）。
#
# 与 run-local.sh / 直接调 run-live.sh 的区别：那两个会连到调用者正在看的
# 真实桌面（本机显示器 / XWayland）。本脚本进来先 unset DISPLAY /
# WAYLAND_DISPLAY / XAUTHORITY，任何子命令都不可能碰到本机显示器。
#
# 用法（全部环境同 run-live.sh）：
#   tools/run-headless.sh hdA 150 /tmp/hdA.png
#   RANCE10_LIVE_SEQ="wait:3000;click:646,738;until:SceneQuestMap:40000;wait:3000" \
#       tools/run-headless.sh hdB 180 /tmp/hdB.png
set -u

# [MEM] 跑测必须限内存：这个引擎有两处历史泄漏（槽号不回收、地图/CG 纹理），
# 不设上限时长时间跑测会把整台机器推到 OOM —— 实测两次都是这么挂的。
# 默认 3G（正常峰值约 300-600 MB），命中上限只会杀死本次游戏进程，
# 不会波及桌面。RANCE10_MEM_CAP=0 才关闭（不推荐），其他值如 6G 可自行收紧。
MEM_CAP="${RANCE10_MEM_CAP:-3G}"
if [ -z "${RANCE10_MEM_CAP_ACTIVE:-}" ] && [ "$MEM_CAP" != "0" ]; then
    if command -v systemd-run >/dev/null 2>&1 &&
       systemd-run --user --scope -q -p MemoryMax="$MEM_CAP" -p MemorySwapMax=0 true 2>/dev/null; then
        export RANCE10_MEM_CAP_ACTIVE=1
        exec systemd-run --user --scope -q -p MemoryMax="$MEM_CAP" \
             -p MemorySwapMax=0 bash "$0" "$@"
    fi
    echo "WARNING: 无 systemd-run，本次跑测不受内存上限保护（RANCE10_MEM_CAP=$MEM_CAP）" >&2
fi

TAG="${1:-headless}"
SECS="${2:-180}"
SHOT="${3:-/tmp/headless_${TAG}.png}"
# [D170] 路径锚点：向上找到 tools/lib/common.sh —— 这样一来脚本放到
# 任何子目录（run/ build/ env/）都不用改路径计算，只改这一行不用动。
_d="$(dirname "$(realpath "$0")")"; while [ ! -f "$_d/lib/common.sh" ] && [ "$_d" != "/" ]; do _d="$(dirname "$_d")"; done; . "$_d/lib/common.sh"
HERE="$TOOLS_DIR"

# 硬约束：切断与本机图形会话的一切联系
# [D249] 先把真实桌面的 DISPLAY/XAUTHORITY 存下来，再隔离。
# `XSYS4_REAL_DISPLAY=1` 时用存下来的值走硬件 GL（默认仍隔离）。
_REAL_DISPLAY="${DISPLAY:-}"
_REAL_XAUTH="${XAUTHORITY:-}"
unset DISPLAY WAYLAND_DISPLAY XAUTHORITY

# [D588] 真实桌面默认必须真全屏：否则 mutter/GNOME 会按 _NET_WORKAREA
# 压成 1854x1011 / 0.936，游戏画面和点击坐标都偏。无头 Xvfb 不受影响。
if [ "${XSYS4_REAL_DISPLAY:-0}" = "1" ] && [ -z "${XSYS4_FULLSCREEN:-}" ]; then
    export XSYS4_FULLSCREEN=1
fi

# 从 :90 起找空闲 display，避开 :0/:1 等真实会话以及别人的 Xvfb
# [D219] 两个跑测并行启动时，光靠 -e 检查会让它们同时选中同一个 display
# （实测两个进程都抢到 :90，后者把前者的 X server 打断：
#  "XIO: fatal IO error 11 ... X connection to :90 broken"）。
# 用 mkdir 原子占位：谁先建目录谁拿锁，拿不到的继续往后找。
DNUM=""
LOCK=""
for n in $(seq 90 120); do
    [ -e "/tmp/.X${n}-lock" ] && continue
    [ -e "/tmp/.X11-unix/X${n}" ] && continue
    if mkdir "/tmp/.xsys4_X${n}.lock" 2>/dev/null; then
        LOCK="/tmp/.xsys4_X${n}.lock"
        DNUM="$n"
        break
    fi
done
if [ -z "$DNUM" ]; then
    echo "no free X display in :90..:120" >&2
    exit 1
fi

XPID=""
cleanup() {
    if [ -n "$XPID" ]; then
        kill "$XPID" 2>/dev/null || true
        wait "$XPID" 2>/dev/null || true
    fi
    [ -n "$LOCK" ] && rmdir "$LOCK" 2>/dev/null || true
}
trap cleanup EXIT INT TERM

RES="${RANCE10_HEADLESS_RES:-1920x1080x24}"
# [D249] 硬件加速开关：Xvfb 没有 DRI3/GLX 硬件，跑测必然 llvmpipe。
# 真实桌面（本机 DISPLAY=:1 是 Xwayland + Intel UHD）实测
#   direct rendering: Yes / renderer: Mesa Intel(R) Graphics (ADL-N)
# 设 XSYS4_REAL_DISPLAY=1 就跳过 Xvfb、直接用当前 $DISPLAY ——
# 代价是会在这块真屏上弹窗口、xdotool 也会动真实鼠标。
if [ "${XSYS4_REAL_DISPLAY:-0}" = "1" ]; then
    if [ -z "$_REAL_DISPLAY" ]; then
        echo "XSYS4_REAL_DISPLAY=1 但进入脚本时 DISPLAY 为空" >&2
        exit 1
    fi
    DISPLAY="$_REAL_DISPLAY"
    [ -n "$_REAL_XAUTH" ] && export XAUTHORITY="$_REAL_XAUTH"
    echo "REAL DISPLAY=$DISPLAY（跳过 Xvfb，走硬件 GL）"
    DNUM="${DISPLAY#:}"
    XPID=""
    SOCK=""
else
Xvfb ":${DNUM}" -screen 0 "$RES" -nolisten tcp -ac -noreset \
    > "/tmp/xvfb_${DNUM}.log" 2>&1 &
XPID=$!

SOCK="/tmp/.X11-unix/X${DNUM}"
for _ in $(seq 1 60); do
    [ -S "$SOCK" ] && break
    if ! kill -0 "$XPID" 2>/dev/null; then
        echo "Xvfb died on startup; see /tmp/xvfb_${DNUM}.log" >&2
        exit 1
    fi
    sleep 0.1
done
if [ ! -S "$SOCK" ]; then
    echo "Xvfb socket $SOCK never appeared" >&2
    exit 1
fi

fi
export DISPLAY=":${DNUM}"
echo "HEADLESS DISPLAY=$DISPLAY Xvfb_pid=${XPID:-none} RES=$RES"
if [ "${XSYS4_REAL_DISPLAY:-0}" = "1" ]; then
    echo "!! 正在使用真实显示器（窗口会出现在本机屏幕上）"
else
    echo "本机显示器未参与；日志与截图仍写到 run-live.sh 的既有位置"
fi

# 引擎 core dump 之后 run-live.sh 可能卡在 xdotool --sync / ffmpeg x11grab
# 的等待上（实测卡了 7 分钟不退）。外层再包一层硬超时，保证 Xvfb 一定
# 被 trap 回收，不把后续跑测堵死。
HARD=$((SECS + 90))
timeout -k 5 "$HARD" "$TOOLS_DIR/run/run-live.sh" "$TAG" "$SECS" "$SHOT"
RC=$?
if [ "$RC" -eq 124 ] || [ "$RC" -eq 137 ]; then
    echo "run-live.sh 未在 ${HARD}s 内结束（rc=$RC），已强制收尾；看 logs/live_${TAG}.log" >&2
fi
exit "$RC"
