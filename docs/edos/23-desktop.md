# 23. Desktop startup and ownership

There are two entry paths. `NANOWM` starts a desktop session from the DDOS console. Under runit, the `desktop` program invokes `NtStartDesktop` inside the existing native session.

## Trace the runit path

`start_desktop` checks for an init session and framebuffer. A missing prerequisite returns `ENODEV`. A live desktop server returns `EBUSY`. The kernel creates Nano-X with the larger server image, records the owner and sets that owner to `WAIT_DESKTOP`.

`desktop_step` checks for the server's listener at `/tmp/.nano-X`. Once listening, it starts NanoWM and the taskbar, followed by the optional startup application. The taskbar receives power permission. Ordinary desktop children do not inherit an unrestricted right to shut down the machine.

When Esc ends the desktop, `stop_desktop` finishes members, frees their slots, clears pending console input and restores the owner's return value and runnable state. The original interactive shell can continue.

## Diagnose startup

A visible console proves firmware output works. A missing launcher can still mean the server never reached its listener, the manager exited, or an executable is absent from `B:/bin`. Compare a direct `NANOWM` run with `desktop` under runit to separate display issues from owner-session setup.

## Source files

[`edos/kernel/startup/desktop.c`](../../edos/kernel/startup/desktop.c) · [`edos/kernel/startup/desktop_state.h`](../../edos/kernel/startup/desktop_state.h) · [`edos/kernel/task/scheduler.c`](../../edos/kernel/task/scheduler.c) · [`ddos/desktop/desktop.c`](../../ddos/desktop/desktop.c)

---

[← Framebuffer mapping and presentation](22-graphics.md) · [EDOS chapters](README.md) · [Disk authorization and doas →](24-authorization.md)
