# 17. From a draw call to the screen

A client can paint a background, several controls and a title during one update. Presenting each intermediate rectangle separately can expose unfinished panels. The server tracks the region that changed and submits a combined rectangle.

## Work through an update

Consider two disjoint buttons repainted in one frame. The damage code clips changes to the screen and grows one bounding box. The space between the buttons is copied too. Redrawing opposite corners can cost almost as much as a full refresh.

Frame markers defer presentation while a client paints. There are 16 tracking slots. A marker expires after 250 ms without activity or 1500 ms total. With no active frame, the worker can submit damage after 13 ms of quiet or 42 ms since the first change. These are timing thresholds. They provide no synchronization with monitor refresh.

## Diagnose a partial repaint

Compare the damaged bounds with the rectangle passed to `DDOS_FB_PRESENT`. If the submitted region includes the missing pixels, inspect the [kernel framebuffer copy](../edos/22-graphics.md). If a window only updates after another window crosses it, check the original drawing path for missing damage.

## Source files

[`ddos/desktop/present.c`](../../ddos/desktop/present.c) · [`ddos/desktop/desk_ui.h`](../../ddos/desktop/desk_ui.h) · [`ddos/ports/microwindows/prepare.py`](../../ddos/ports/microwindows/prepare.py)

---

[← Nano-X and NanoWM startup](16-desktop.md) · [DDOS chapters](README.md) · [Launcher, shortcuts and input →](18-launcher.md)
