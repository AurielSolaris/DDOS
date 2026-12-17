# MiniSkia

Phases 1 and 2 implement bounded scalar C11 pixel and shape operations for 32-bit EDOS
and host testing. The archive has no Skia build or runtime dependency.
The Phase 0 repository audit used DDOS `3147178be44d60eb088e1061079f224c3b94a0e2`.

* [C API and ownership](API.md) and [public header](include/miniskia.h)
* [Host and EDOS dependencies, memory budget and blockers](DEPENDENCIES.md)
* [Pinned source map and license inventory](UPSTREAM.md)

## Independence and licensing

MiniSkia operates on caller-accessible memory. Keep Nano-X, NanoWM,
Microwindows and other desktop rendering code out of the library, examples,
tests and future display adapters. No desktop drawing calls, IPC, headers,
shared renderer state or fallback renderer. The standalone builder uses only
common toolchain helpers from DDOS. Any future device adapter belongs outside
the core and must work independently of the desktop.

Original MiniSkia work uses the [Apache License, Version 2.0](LICENSE).
[Skia-derived portions](UPSTREAM.md) retain their [BSD terms](LICENSES/Skia.txt).
Keep the [NOTICE](NOTICE) and both licenses with distributions.

## Build from the repository root

```sh
python3 tools/build_miniskia.py
python3 tools/build_miniskia.py --test --scalar
python3 tools/build_miniskia.py --bench
python3 build.py --miniskia
```

The standalone builder uses Clang and llvm-ar. It tracks core C files,
headers and command lines separately for i386, tests and benchmarks.
Link `build/libminiskia.a` after application objects and distribute
`build/libminiskia.LICENSE.txt` with binaries. Include
`ddos/graphics/miniskia/include`. The DDOS flag builds the archive alongside
normal images. No application links it automatically.

`--test` runs the foundation and raster host suites under ASan/UBSan.
NASM assembles the SDK startup. LLD links a compact surface smoke ELF
and a normal static i386 raster smoke ELF with the native SDK libc.
Use `--no-sanitize` where sanitizer runtimes are unavailable. The only backend
is scalar. `--bench` times clear, copy, over and AA ellipse coverage on 128 × 64 host tiles with
Clang loop and SLP vectorization disabled. Timings are local baselines only.

## Borrow a small tile

```c
#include "miniskia.h"

ms_status paint_tile(unsigned char *pixels, size_t bytes)
{
    ms_surface tile = {0};
    ms_status result = ms_wrap(&tile, pixels, bytes, 128, 64, 512);
    if (result == MS_OK)
        result = ms_clear(&tile, 0xff204080u);
    ms_style fill = {0xc0ff8000u, MS_SRC_OVER, 0, 1};
    if (result == MS_OK)
        result = ms_draw_round_rect(&tile, (ms_rect){8, 8, 120, 56}, 10, fill, NULL);
    ms_destroy(&tile);
    return result;
}
```

This tile needs 32 KiB. Supply it from a normal task with verified headroom.
The compact SDK stack is only 4 KiB. See the memory audit before sizing
buffers. Desktop presentation, paths, transforms, gradients, text, SIMD and device
access remain outside the implemented API.

## Phase 1 verification

Host tests cover 65,536 alpha/channel pairs, a mixed-color fixture,
262,144 source rectangle and destination combinations, canaries, clipping,
unaligned rows, short spans, overflow, aliasing and allocation failure.
The source-over oracle uses the audited integer formula. No upstream image
comparison has been performed. The i386 archive linked
with the SDK, and an isolated desktop packaging comparison with fixed UUID
and timestamps produced identical system images with and without the flag.

## Phase 2 verification

[Raster tests](tests/raster.c) check masks, round caps, closed strokes,
coverage blending, symmetry, clip tiling, shared edges, arithmetic limits,
invalid input and row canaries. Geometry uses integer eighths of a pixel.
The optional 4×4 grid approximates coverage. Drawing scans the clipped
bounding box, so a long diagonal can cost substantially more than a short
horizontal line. No optimized path or Skia pixel equivalence is claimed.

The [offscreen guest test](tests/raster_smoke.c) uses native DDOS allocation
callbacks, verifies math results and checks circle pixels on 64 successive
owned surfaces. It returned `Native exit 0` in a BIOS QEMU i386 snapshot.
To reproduce after `--test`, install the ELF under a short command name.

```sh
cp build/miniskia/i386/raster_smoke.elf build/mscheck
python3 build.py --file build/mscheck --system-image build/ms-test.ext2
python3 boot.py --system-image build/ms-test.ext2
```

Enter `RUN /bin/mscheck`. The smoke program uses the DDOS SDK directly.
No desktop, framebuffer, musl sysroot or glibc is required by the guest
binary. Hosted tests use host test facilities.

## Implementation and acceptance plan

Each row requires separate approval. Start with failing tests, implement the
smallest subset, run the checks, review ownership, arithmetic and notices, then
report changed files and open issues and stop.

| Phase | Scope | Evidence required before moving on |
|---|---|---|
| 1 complete | Surface lifecycle, PM32, clear, clip, copy, Src and SrcOver, opaque output conversion | Exhaust byte pairs for premultiplication, compare over against the pinned integer rule, test alpha endpoints, padded and unaligned rows, canaries, insufficient capacity, extreme coordinates, aliases and injected allocation failures |
| 2 complete | Rectangles, lines, ovals, rounded rectangles, strokes, coverage and clipping | Golden masks for boundaries, symmetry, degenerate shapes and adjacent edges |
| 3 | Paths, bounded curve subdivision, winding, affine transforms and path clips | Both fill rules, malformed paths, subdivision limits and transform fixtures |
| 4 | Paint, gradients, opacity, Porter-Duff and image sampling | Stop boundaries, transparent edges, nearest and bilinear pixel fixtures |
| 5 | FreeType faces, UTF-8, grayscale glyphs, metrics, bounded cache and fallback evaluation | Pinned font, invalid UTF-8, baseline, eviction and teardown under failure |
| 6 | Bounded blur, shadows, rounded clips, tint, glass and filters | Impulse response, tile seams, peak scratch and failure behavior |
| 7 | Profile scalar spans before considering x86 specializations | Repeatable timings, CPUID and OS state checks, forced scalar, unaligned tails, i386 ABI and equivalence tests |
| 8 | Standalone demo with an independent EDOS output adapter and dirty regions | Verify authorized display access without a desktop, QEMU UEFI output, damage bounds and memory use |
| 9 | Evaluate shared surfaces, compositor, widgets, Lua or GPU only after stability | Separate proposals and budgets |
