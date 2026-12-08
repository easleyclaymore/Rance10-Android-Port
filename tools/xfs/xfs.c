/* xfs —— 给指定窗口发 _NET_WM_STATE_FULLSCREEN（EWMH）。
 * 用法：xfs <window-id> on|off
 * 为什么需要它：GNOME/mutter 把窗口限制在 _NET_WORKAREA（这里 66,32,1854,1048），
 * 引擎自己「无边框铺满」只拿到 1920x1043，画面被压 0.966 并下移 37px。
 * 真正的全屏必须走 WM 协议，mutter 收到后会把它铺到 1920x1080 并盖住顶栏。 */
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv)
{
	if (argc < 3) {
		fprintf(stderr, "usage: %s <wid> on|off\n", argv[0]);
		return 2;
	}
	Display *d = XOpenDisplay(NULL);
	if (!d) {
		fprintf(stderr, "xfs: cannot open display\n");
		return 1;
	}
	Window w = (Window)strtoul(argv[1], NULL, 0);
	int on = (argv[2][0] == '1' || argv[2][0] == 'o' || argv[2][0] == 'y');
	Atom state = XInternAtom(d, "_NET_WM_STATE", False);
	Atom fs = XInternAtom(d, "_NET_WM_STATE_FULLSCREEN", False);

	XEvent e;
	memset(&e, 0, sizeof(e));
	e.xclient.type = ClientMessage;
	e.xclient.window = w;
	e.xclient.message_type = state;
	e.xclient.format = 32;
	e.xclient.data.l[0] = on ? 1 : 0;	/* 1=add 0=remove */
	e.xclient.data.l[1] = (long)fs;
	e.xclient.data.l[2] = 0;
	e.xclient.data.l[3] = 1;			/* 来源：普通应用 */
	e.xclient.data.l[4] = 0;

	XSendEvent(d, DefaultRootWindow(d), False,
		   SubstructureRedirectMask | SubstructureNotifyMask, &e);
	XFlush(d);
	XCloseDisplay(d);
	printf("xfs: %s fullscreen on window 0x%lx\n", on ? "add" : "remove", w);
	return 0;
}
