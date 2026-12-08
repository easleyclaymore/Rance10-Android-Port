#!/bin/sh
# 编译 tools/bin/xfs：给引擎窗口发 _NET_WM_STATE_FULLSCREEN（真全屏）。
# 为什么需要：GNOME/mutter 把窗口限制在 _NET_WORKAREA，引擎自己的「无边框铺满」
# 只能拿到 1920x1043（纵向压 0.966、下移 37px），点击坐标对不上。
set -e
cd "$(dirname "$0")"
mkdir -p ../bin
cc -O2 -o ../bin/xfs xfs.c -lX11
echo "built: $(realpath ../bin/xfs)"
