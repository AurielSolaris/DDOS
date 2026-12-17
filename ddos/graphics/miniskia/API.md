# MiniSkia public API

See [miniskia.h](include/miniskia.h) for C11 declarations. The descriptor
lives in caller storage so wrapping requires no allocation. Return codes
are in `ms_status`.

| Function | Contract |
|---|---|
| `ms_premultiply` | Convert a straight word to PM32, rounding each color product to nearest. |
| `ms_wrap` | Borrow a writable buffer with explicit byte capacity and byte stride. |
| `ms_create` | Allocate and zero one owned buffer. The allocator must return a distinct writable block of the requested size or NULL. |
| `ms_destroy` | Reset and release owned storage. NULL is safe. |
| `ms_clip` | Intersect two signed half-open rectangles. |
| `ms_clear` | Replace every active pixel with the supplied straight color after premultiplication. |
| `ms_blit` | Copy or composite a source rectangle into a destination surface. |
| `ms_export` | Convert a clipped area to opaque BGRX8 or RGBX8 bytes in separate storage. |

## Invariants

* Start with a zeroed descriptor. Reject live outputs. Wrapping borrows an
  existing writable array until destroy. Creating obtains one tight transparent
  buffer through a required callback pair. Store the release function and context
  by value. Context must outlive the surface. Failed initialization leaves an
  empty output empty. Destroy releases owned pixels once and resets the descriptor.
  Empty destruction is safe. Never copy or edit a live descriptor. Callers
  serialize access and keep descriptor storage disjoint from pixels.
* Straight and premultiplied words use numeric 0xAARRGGBB. Store PM32 as
  B,G,R,A bytes independent of host alignment and byte order. Use byte access.
  Inputs to reads must be initialized with each color component at most alpha.
  Clear replaces active pixels. Blit Src copies and SrcOver uses the
  [selected integer rule](UPSTREAM.md). No implicit gamma conversion.
* Require positive dimensions. Check width against INT32_MAX / 4 before
  computing row bytes. Require stride at least row bytes and at most INT32_MAX.
  Check height minus one against (INT32_MAX minus row bytes) / stride before
  computing the last row offset. Require capacity through the last active byte.
  Revalidate before operations. Never touch padding or form a pointer past the
  last row. A caller must supply truthful live spans.
* Rectangles are half open. Intersect by extrema, returning an all-zero empty
  rectangle on no intersection. Empty or inverted draws succeed without writes.
  Map the original area origin to (x,y), clip both ends together using widened
  signed intermediates, then form offsets. For nonempty operations reject overlapping active buffer
  envelopes for blit and export before writing, including self-blits. On flat
  i386 check address ranges with uintptr_t differences without wrapping endpoints.
* Export packs the clipped region at output origin with the same span checks.
  Composite over black by retaining premultiplied RGB and set X to zero.
  Support only the listed byte layouts. An adapter must validate device masks
  and choose layout or reject the mode. No hardware pointers or syscalls here.
  Invalid pointers, enums or allocator pairs return MS_INVALID, invalid sizes
  MS_RANGE, allocation failure MS_NOMEM and overlap MS_ALIAS. Validate before
  mutation. Raw pixel access uses the descriptor and byte stride.

## Phase 2 drawing

All five drawing functions return `ms_status` and take a destination, geometry,
an `ms_style` by value and a final optional `const ms_rect *clip`. NULL selects
the surface. The clip is half open and intersects the surface without changing
the original geometry. Empty clips and valid empty shapes draw nothing.

| Function | Geometry |
|---|---|
| `ms_draw_rect` | Integer edge bounds. Square corners. Full int32 range. |
| `ms_draw_round_rect` | Bounds and a circular corner radius clamped to half the shorter side. Zero selects square corners. |
| `ms_draw_ellipse` | Oval inscribed in the bounds. |
| `ms_draw_circle` | Center at the specified integer coordinates and radius in pixels. Zero draws nothing. |
| `ms_draw_line` | Two endpoints and a positive stroke width. Round caps. Equal endpoints form a disk. Odd widths pass through pixel centers at (x+0.5,y+0.5), even widths through (x,y). |

* `color` is straight ARGB. `op` selects MS_SRC or MS_SRC_OVER.
  `width` zero fills closed shapes. Positive widths center a stroke on the
  boundary. Ellipse strokes subtract an inset ellipse from an outset ellipse.
  This approximates a constant-width stroke for eccentric ovals. An empty
  interior leaves the outer shape filled.
* Nonzero `antialias` enables sixteen samples per pixel at offsets 1, 3, 5
  and 7 eighths on each axis. Otherwise use the center sample. For partial
  coverage interpolate the fully composited PM32 pixel and the original pixel
  using the hit count divided by 16, rounding ties upward. Initialize the
  destination before blending or using partial coverage.
* Negative radii, widths outside 0–2048 and zero-width lines return MS_RANGE.
  Curved bounds and each absolute line delta are limited to MS_MAX_EXTENT
  (8192 pixels) before clipping. Circle radius is therefore at most 4096.
  These limits bound squared products in signed 64-bit arithmetic.
  Invalid operators return MS_INVALID. No drawing allocates temporary memory.
