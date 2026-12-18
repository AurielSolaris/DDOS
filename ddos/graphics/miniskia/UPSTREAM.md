# Skia reference and attribution

Audited [Google Skia c496445d4864fd836466ae5d4be51ee259f7684d](https://github.com/google/skia/tree/c496445d4864fd836466ae5d4be51ee259f7684d).
Run from the DDOS root for research only.

```sh
sh tools/setup-references.sh --skia-only
git -C .ref/skia rev-parse HEAD
git -C .ref/skia status --short
cmp .ref/skia/LICENSE ddos/graphics/miniskia/LICENSES/Skia.txt
```

Require the exact commit and a clean tree before extracting anything. Setup
checks HEAD on reuse and leaves local edits intact. Normal setup skips Skia.
No dependency sync, GN configuration or C++ compilation is required.
The Phase 1 adaptations live in [core/surface.c](core/surface.c) and
[core/internal.h](core/internal.h). The source
header retains the relevant notices. The archive build supplies a companion
license file.

## Phase 1 dependency cuts

Paths below are relative to the pin. Arrows trace the useful logic. The C
side requires only fixed-width integers, sizes, byte access and optional
allocator callbacks. No Skia types cross the boundary.

| Feature | Upstream chain | Phase 1 adaptation |
|---|---|---|
| Alpha and packing | src/core/SkColor.cpp SkPreMultiplyARGB → src/core/SkColorPriv.h SkPremultiplyARGBInline → include/private/SkMath.h SkMulDiv255Round → SkMul16ShiftRound | Retain rounded byte products. Replace configurable component shifts with explicit PM32 byte order. |
| Source over | src/core/SkBlitRow_D32.cpp row dispatch and src/opts/SkBlitRow_opts.h for context. Select src/core/SkColorPriv.h SkPMSrcOver → SkAlpha255To256 | Expand packed lanes to unsigned scalar channels. Omit dispatch, SkOpts and vector types. |
| Layout | src/core/SkBitmap.cpp setInfo → include/core/SkImageInfo.h validRowBytes and src/core/SkImageInfo.cpp computeByteSize → src/core/SkSafeMath.h | Keep checked last active byte and signed size ceiling. Accept arbitrary byte padding via byte access. Replace pixel refs and allocators with a borrowed view or one owned allocation. |
| Clip and clear | src/core/SkPixmap.cpp erase → src/core/SkRect.cpp SkIRect::intersect and typed memsetT | Keep extrema and empty rejection. Replace float conversion and typed fills with one premultiplication and a scalar row loop. |
| Src copy and export | src/core/SkConvertPixels.cpp rect_memcpy → src/core/SkRectMemcpy.h SkRectMemcpy. Inspect RGBA_to_BGRA swizzle dispatch separately | Copy only disjoint clipped spans. Replace template pointer offsets and general color transforms with checked row offsets and two explicit output layouts. |

Reference arithmetic for byte values uses unsigned products. Premultiplication
rounds channel × alpha / 255 to nearest. For source over, add the source
channel to floor(destination channel × (256 − source alpha) / 256), saturating
RGB to 255. Apply the same weighting to alpha. For example, source alpha 128
over destination alpha 1 gives 128. Compare specifically to SkPMSrcOver.
The high and low precision stages in src/opts/SkRasterPipeline_opts.h use
other arithmetic. Record the actual backend for any external golden images.

## Local symbol ledger

All paths in the table above use the same immutable revision. Combine the
[revision root](https://github.com/google/skia/blob/c496445d4864fd836466ae5d4be51ee259f7684d/src/core/SkColorPriv.h)
and the listed paths when reviewing individual files.

* `premul` and `ms_premultiply` adapt SkMul16ShiftRound and
  SkPremultiplyARGBInline. `ms_blit` adapts SkPMSrcOver with byte lanes.
  The `colors` test in tests/foundation.c checks integer arithmetic directly.
* `extent` and `validate` replace computeByteSize and SkSafeMath with bounds
  before multiplication. `ms_wrap`, `ms_create` and `ms_destroy` implement
  local ownership semantics tested by `lifetime`. SkBitmap was context only.
* `ms_clip` adapts SkIRect::intersect with explicit empty output. `ms_clear`
  specializes the SkPixmap erase concept. `ms_blit` uses SkRectMemcpy's row
  traversal with local two-sided clipping in `clip_axis`. `ms_export` is a
  local byte conversion. The `geometry` and `rows` tests use hand-specified
  bytes and an independent per-pixel coordinate oracle. All passed locally.
  No SkOpts, color-management or raster pipeline code was imported.

## Phase 2 source ledger

The same pin applies to [raster/raster.c](raster/raster.c). Local masks and
coverage samples are hand-derived in [tests/raster.c](tests/raster.c).

| Pinned reference | Local decision |
|---|---|
| [SkScan.cpp FillIRect](https://github.com/google/skia/blob/c496445d4864fd836466ae5d4be51ee259f7684d/src/core/SkScan.cpp#L17) | `prepare` and `raster` intersect a rectangular clip with the surface and geometry envelope. Omit SkRegion iteration and virtual blitters. |
| [SkScan_Hairline.cpp FrameRect](https://github.com/google/skia/blob/c496445d4864fd836466ae5d4be51ee259f7684d/src/core/SkScan_Hairline.cpp#L791) | `closed` uses centered half-width outsets and insets. Sample the difference once to avoid overlapping corner blends. Empty input draws nothing. |
| [SkRRect.cpp setRectXY](https://github.com/google/skia/blob/c496445d4864fd836466ae5d4be51ee259f7684d/src/core/SkRRect.cpp#L54) | `closed` specializes the equal-radius clamp with integer arithmetic. `contains` uses a local implicit ellipse test. |

Inspected src/core/SkDraw.cpp drawOval and drawRRect, src/core/SkPathBuilder.cpp
addOval and addRRect, src/core/SkStroke.cpp strokePath, src/core/SkScan_Hairline.cpp
HairLineRgn and src/core/SkScan_Antihair.cpp scale_alpha_by_coverage.
Their path, stroker, fixed-point hairline and blitter dependencies are excluded.
`on_line` uses a local projection and squared-distance test. `composite`
interpolates the Phase 1 result using 4×4 coverage. The scalar tests passed.
The relevant 2006 Android and 2012 Google notices are retained.

## Phase 3 source ledger

[Path construction and filling](geometry/path.c) and [affine math](geometry/matrix.c)
retain the 2015 Google and 2006 Android notices for the adapted portions.
All links below use the same pinned revision.

| Reference | Decision and local symbols |
|---|---|
| [SkPathBuilder.cpp lineTo, quadTo and cubicTo](https://github.com/google/skia/blob/c496445d4864fd836466ae5d4be51ee259f7684d/src/core/SkPathBuilder.cpp#L181) | `append` records a verb and control points in one caller-owned command. Require an explicit initial move. Omit vector growth, shape classification and conic weights. |
| [SkGeometry.cpp SkChopQuadAt](https://github.com/google/skia/blob/c496445d4864fd836466ae5d4be51ee259f7684d/src/core/SkGeometry.cpp#L174) and [SkChopCubicAt](https://github.com/google/skia/blob/c496445d4864fd836466ae5d4be51ee259f7684d/src/core/SkGeometry.cpp#L477) | `flatten` specializes midpoint interpolation with scalar point pairs and a bounded pending stack. The chord test and precision limits are local. |
| [SkMatrix.cpp setSinCos](https://github.com/google/skia/blob/c496445d4864fd836466ae5d4be51ee259f7684d/src/core/SkMatrix.cpp#L442) and [setConcat](https://github.com/google/skia/blob/c496445d4864fd836466ae5d4be51ee259f7684d/src/core/SkMatrix.cpp#L617) | `ms_rotate` and `ms_concat` retain affine coefficient order and postmultiplication. Omit perspective, type caches and matrix dispatch. Range reduction and series are local. |
| [SkEdgeBuilder.cpp buildPoly](https://github.com/google/skia/blob/c496445d4864fd836466ae5d4be51ee259f7684d/src/core/SkEdgeBuilder.cpp#L229) and [SkScan_Path.cpp walk_edges](https://github.com/google/skia/blob/c496445d4864fd836466ae5d4be51ee259f7684d/src/core/SkScan_Path.cpp#L119) | `build_edges` closes contours. `crossings` and `scan_tile` use signed winding or parity. Replace path iterators, sorted active lists and blitters with quantized edges, integer comparisons and per-tile winding changes. |
| [SkRasterClip.cpp op](https://github.com/google/skia/blob/c496445d4864fd836466ae5d4be51ee259f7684d/src/core/SkRasterClip.cpp#L185) | Use as a reference for independent mask transformation and intersection. The local sample-by-sample intersection avoids SkRegion and AA clip storage. |

The [path tests](tests/path.c) use analytic expectations and a local
point-in-polygon reference. The host tests and i386 guest smoke check passed.
No third-party math code, tables or Skia runtime facilities were added.

## Phase 4 source ledger

All references use the revision above. Original C glue follows Apache 2.0.
Adaptations retain the BSD notices in each module and NOTICE.

* [Porter-Duff](blend/porter_duff.c) adapts src/core/SkBlendMode.cpp
  SkBlendMode_AsCoeff and src/opts/SkRasterPipeline_opts.h BLEND_MODE and
  scale_1_float into ms_composite and ms_modulate. Keep twelve modes,
  scalar byte weights and the Phase 1 over rule. Omit pipeline dispatch.
* [Gradient sampling](paint/gradient.c) follows src/shaders/gradients/
  SkLinearGradient.cpp pts_to_unit_matrix and SkRadialGradient.cpp
  appendGradientStages via SkGradientBaseShader.cpp appendStages and the
  gradient stage in src/opts/SkRasterPipeline_opts.h. Replace matrix stages
  with projection and normalized distance, clamp stops and interpolate PM32.
* [Images](paint/image.c) follows src/shaders/SkImageShader.cpp nearest
  boundary bias and appendStages through save_xy and bilinear_setup in
  src/opts/SkRasterPipeline_opts.h. map_axis and sample use bounded rational
  coordinates with one final rounding. Omit codecs and tiling modes.
* [Paint fixtures](tests/paint.c) use independent normalized blend equations
  and hand-derived and rational sample values. Host and guest checks passed.

## Later audit entry points

These are candidates only. Trace each selected symbol and its transitive
dependencies again before translation.

* Phase 5 — src/ports/SkFontHost_FreeType.cpp and
  src/ports/SkFontHost_FreeType_common.cpp for glyph conventions. Call the
  existing FreeType C port directly.
* Phases 6–7 — src/core/SkMaskBlurFilter.cpp and src/opts/SkBlitRow_opts.h
  for bounded filter and span studies. Reassess scratch and ISA assumptions.
* Phase 8 requires an independent EDOS device adapter outside the core.

## License ledger

* Preserve [Skia's BSD three-clause text](LICENSES/Skia.txt) in source and
  binary distribution materials. Retain individual file notices. Examples
  include Copyright 2006 The Android Open Source Project in SkColorPriv.h,
  SkMath.h and SkRect.cpp, Copyright 2010 Google Inc. in SkImageInfo.cpp,
  Copyright 2017 Google LLC in SkSafeMath.h and Copyright 2023 Google LLC
  in SkRectMemcpy.h. Check each file separately, including third-party code.
* Original MiniSkia work uses [Apache 2.0](LICENSE). Preserve [NOTICE](NOTICE)
  and the upstream BSD terms when distributing adaptations. The repository
  MIT license continues to cover shared DDOS infrastructure.
* For musl retain
  .ref/musl/COPYRIGHT (MIT and file-specific notices). No musl source imported.
  Before text integration review .ref/freetype/LICENSE.TXT, the FTL or GPLv2
  choice, credit requirements and bundled module notices.
* For each adaptation add a record here with local file and symbol, immutable
  upstream URL and symbol, dependency cuts, copied notices, behavioral changes,
  fixture provenance and test results. Diff the sources and license on pin
  changes. No third-party subtree is approved by the top-level notice alone.
