# 18. Console, keyboard and mouse

The bootstrap shell calls platform input and text routines. Native programs use descriptors, so an application can disagree with the shell about key handling even when the hardware is functioning.

## Compare firmware paths

BIOS uses the firmware bridge for keyboard and video services. UEFI draws glyphs into the GOP framebuffer and polls the PS/2 controller. The PS/2 driver examines the auxiliary-data bit to distinguish mouse traffic from keyboard bytes. Separate queues keep a mouse packet from becoming a character.

Arrow and function keys may arrive as extended codes. `console_key` translates them into the DDOS key namespace. `console_take_key` consumes the selected key and applies carriage-return conversion when the mode requests it. The native device layer also handles window size and a subset of terminal control sequences.

## Test a key from both sides

At the shell, type and erase a character. In a Lua-enabled build enter `LUA`, edit a line and press Ctrl-D at an empty prompt. If only Lua behaves unexpectedly, inspect the port's line editor and console mode before the scan-code tables.

Mouse data is exposed through `/dev/mouse0` only when the auxiliary device responds. Each successful read returns one three-byte report. The Nano-X input adapter converts relative motion and button bits into desktop events.

## Source files

[`src/kernel/console.c`](../../src/kernel/console.c) · [`src/drivers/ps2.c`](../../src/drivers/ps2.c) · [`src/boot/uefi/platform.c`](../../src/boot/uefi/platform.c) · [`edos/kernel/io/devices.c`](../../edos/kernel/io/devices.c) · [`edos/include/edos/console_keys.h`](../../edos/include/edos/console_keys.h)

---

[← EHCI and USB mass storage](17-usb.md) · [EDOS chapters](README.md) · [Ethernet, ARP and DNS →](19-ethernet.md)
