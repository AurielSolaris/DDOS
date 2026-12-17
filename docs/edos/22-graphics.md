# 22. Framebuffer mapping and presentation

Run `python boot.py --uefi` and launch `NANOWM` on an image containing the desktop. Follow the framebuffer from GOP to `/dev/fb0` before debugging a client drawing operation.

## Validate the surface

The pitch is `stride × 4` bytes. The full length is `stride × height × 4`. A 1280×720 surface with stride 1280 occupies 3,686,400 bytes, exactly 900 pages. Padded scanlines change that calculation. The shared native mapping requires a page-aligned framebuffer no larger than 8 MiB.

The device layer implements fixed and variable screen information requests. `mmap2` requires a full-device mapping and checks protection against the open mode. The shadow mapping uses a distinct page offset and requires the desktop server. Only one framebuffer mapping is active per task.

## Follow an update

Nano-X can draw into a RAM shadow, then request presentation of a changed rectangle through `DDOS_FB_PRESENT`. This is an ioctl selector. Passing it as a top-level service number bypasses the intended dispatch. The platform copies pixels to the hardware surface using scalar or available SSE2 code.

Missing graphics can mean unavailable GOP, a size mismatch or missing desktop binaries. Tearing is a different issue. This path performs software copies without synchronized page flipping.

MiniSkia can export opaque BGRX8 and RGBX8 rows into caller memory. No
framebuffer mapping or presentation privilege is needed for this conversion.

See the [MiniSkia memory and mapping audit](../../ddos/graphics/miniskia/DEPENDENCIES.md) for the proposed tile budget and presentation constraints.

## Source files

[`edos/kernel/mm/user_memory.c`](../../edos/kernel/mm/user_memory.c) · [`edos/kernel/io/devices.c`](../../edos/kernel/io/devices.c) · [`src/arch/x86/domains.c`](../../src/arch/x86/domains.c) · [`ddos/desktop/present.c`](../../ddos/desktop/present.c)

---

[← TCP streams and the HTTP client](21-tcp.md) · [EDOS chapters](README.md) · [Desktop startup and ownership →](23-desktop.md)
