# DDOS and EDOS feasibility

## Minimal dependency graph

Caller buffer → checked byte view → clipped rows → fixed-point coverage → scalar PM32 operations.
Owned surfaces add a caller-selected allocator pair. Export adds channel
packing. Presentation and text are independent optional adapters. No core
dependency on files, threads, dynamic loading, syscalls, graphics devices,
libm, Skia, FreeType or Nano-X.

| Facility | Local evidence | Decision |
|---|---|---|
| Integer and size types | Clang freestanding C11, tools/build_common.py, build.py build_native_app | Use stdint.h and stddef.h. Avoid variable 64-bit division and inspect i386 objects for runtime helpers. |
| memcpy, memset, memmove, memcmp | ddos/sdk/include/ddos.h and ddos/sdk/libc.c | Native byte operations. The renderer has no unresolved memory symbols. |
| malloc, free, calloc, realloc, reallocarray | ddos/sdk/heap.c | Native optional callbacks via EDOS mappings. The core owns no global allocator. See [SDK limits](../../../docs/ddos/06-sdk.md). |
| fabsf, floorf, ceilf, sqrtf, sinf, cosf | ddos/sdk/math.c | Available to SDK callers. Current raster code uses only integer arithmetic. Guest smoke checks these helpers separately. |
| Font engine | ddos/ports/freetype/build.py selects TrueType, CFF, SFNT, smooth, raster and cache modules. ddos/ports/microwindows/prepare.py adjusts font_freetype2.c | Phase 5 must budget face and cache memory and verify static linkage separately. |

The Phase 0 musl comparison used `nm -g --defined-only build/musl-sysroot/usr/lib/libc.a`.
Symbol presence does not establish runtime syscall support. The musl build
in ddos/ports/musl/build.sh stages a pinned source archive. The desktop uses
Clang i686-unknown-linux-musl and static LLD in ddos/ports/microwindows/build.sh.
Keep the baseline i386-none-elf object set independent of i686 assumptions.

## Memory and privilege boundaries

See src/include/x86_domains.h, edos/kernel/exec/elf.c, edos/kernel/exec/image.c
and edos/kernel/mm/user_memory.c. Static i386 ELF only. At 4096 bytes per page
the normal task has 384 pages and the desktop server 512. Normal stack uses
16 pages. The loader reserves another three pages when checking load extent,
giving upper bounds of 1460 KiB and 1972 KiB for that extent. Zero-base
images ending within two pages select an eight-page compact layout with a
one-page stack. Never assume a compact application can hold a tile.

Heap growth via set_brk and downward private anonymous mmap2 compete below
the stack. Available contiguous space depends on loaded segments, BSS,
guards and prior mappings. No automatic arrays proportional to image size.
Measure final PT_LOAD extents and allocation failures in the target process.

| Tight PM32 surface | Bytes | Implication |
|---|---:|---|
| 128 × 64 | 32,768 | Initial tile candidate for a normal task |
| 320 × 240 | 307,200 | Small demo candidate after link and heap checks |
| 640 × 480 | 1,228,800 | Leaves 272 KiB after normal stack for everything else |
| 1280 × 720 | 3,686,400 | Exceeds both private images |
| 1920 × 1080 | 8,294,400 | Below 8 MiB but fails page multiple with tight stride |

Add pitch padding per row. Two tiles cost 64 KiB. The descriptor is
28 bytes on i386 with four-byte pointers and size_t. Clear and blit require
constant scratch. Local Clang -Os produced 2,491 bytes of i386 surface text and
3,416 bytes of raster text with zero data and BSS. Linking the archive as
one relocatable object leaves no undefined symbols. The compact surface
test uses 2,707 bytes of text. The normal raster smoke ELF with native SDK
uses 8,811 bytes of text and 8 bytes of BSS. Recheck with llvm-size after
toolchain changes. The latter exceeds the compact code page.
A 32 KiB owned tile plus a 16-byte heap header initially maps nine pages.
The trailing space is available to other allocations. The guest test verifies
repeated allocation and release, not peak application headroom.

Normal native applications run in ring 2. SDK int 0x80 services and translated
Linux i386 calls share entry machinery. See src/arch/x86/domains.c,
ddos/sdk/crt.asm and [service map](../../../docs/edos/11-services.md).
Use only verified services in adapters. Keep device privileges unchanged.

## VRAM and presentation blockers

boot.py defaults to 4096 MiB guest RAM and 512 MiB Standard VGA memory.
`python boot.py --uefi --ram-gib 8 --vram-mib 512` selects separate budgets.
The requested 2048 MiB video setting exceeds the launcher choices. A paused
device probe on local QEMU 11.1.4 bypassed the launcher without booting DDOS.

```sh
printf 'info ramblock\ninfo qtree\nquit\n' | qemu-system-x86_64 -S -m 8192 \
  -nodefaults -display none -monitor stdio -device VGA,vgamem_mb=2048
```

For requests of 256, 512 and 2048 MiB the realized vga.vram sizes were 256,
512 and 512 MiB. pc.ram remained 8192 MiB. A 2 GiB target needs separate
device evaluation, firmware and 32-bit addressability checks, and a managed
mapping interface if applications need offscreen storage. Increasing the
launcher choices alone would misreport capacity. Guest RAM and emulated
VRAM both consume host resources.

* src/boot/uefi/loader.c allocates an optional shadow from guest RAM.
  src/include/native.h and native_fb_configure in src/arch/x86/domains.c
  limit the mapped framebuffer to 8 MiB with page-aligned base and size.
  The mapping sits beyond the private image. It exposes the active surface,
  not the entire video device. Read byte pitch and RGB offsets from device
  info. Red and blue offsets swap between 0 and 16.
* One full shared mapping per task is permitted subject to descriptor access.
  The shadow offset and DDOS_FB_PRESENT ioctl require desktop server ownership.
  edos/kernel/io/devices.c checks the dirty rectangle and selects accelerated
  copies at widths of at least 16 when enabled. src/arch/x86/domain_entry.asm
  and domains.c handle SSE state, CPUID and scanline copies. This is kernel
  presentation acceleration. Future user SIMD needs independent eligibility,
  context preservation tests and a scalar fallback.
* The existing Nano-X server and NanoWM remain separate. Their drawing,
  window, damage and IPC code are excluded from MiniSkia. The earlier
  desktop audit describes the environment only.
* Phase 8 must demonstrate independent output without a running desktop.
  Verify an authorized EDOS display path and exclusive ownership before
  writing to any display. The server-only shadow ioctl remains unavailable
  to an ordinary demo. If no safe standalone route is available, retain
  offscreen output and report the blocker. Never bypass device checks or
  fall back to the desktop renderer.
