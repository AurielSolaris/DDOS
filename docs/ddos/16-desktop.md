# 16. Nano-X and NanoWM startup

```sh
python build.py --desktop
python boot.py --uefi
```

Enter `NANOWM` at the console. Wait for the taskbar, press F2 to open Calculator, then Q to close it. Esc returns to the console. For a shorter test use `python boot.py --calculator` with the same image.

## Trace the components

1. UEFI supplies the framebuffer. Check the graphical console before testing a client.
2. Nano-X owns drawing and input. Its local socket at `/tmp/.nano-X` signals readiness to EDOS.
3. NanoWM manages windows. The taskbar provides desktop shortcuts and the application menu.
4. Calculator and other clients connect to the server. A working taskbar with one broken shortcut points to that client's executable or initialization.

Check `B:/bin` for `nano-X`, `nanowm`, `taskbar` and `calculator` if you selected a custom system image. Under [runit](08-runit.md), the `desktop` client calls `NtStartDesktop`. Follow [session ownership](../edos/23-desktop.md) to see why starting a second server can fail.

## Source files

[`ddos/desktop/desktop.c`](../../ddos/desktop/desktop.c) · [`ddos/ports/microwindows/build.sh`](../../ddos/ports/microwindows/build.sh) · [`ddos/ports/microwindows/prepare.py`](../../ddos/ports/microwindows/prepare.py) · [`edos/kernel/startup/desktop.c`](../../edos/kernel/startup/desktop.c)

---

[← Disk inspection and authorization](15-disks.md) · [DDOS chapters](README.md) · [From a draw call to the screen →](17-presentation.md)
