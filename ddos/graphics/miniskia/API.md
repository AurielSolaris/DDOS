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

* `color` is straight ARGB. `op` selects a Porter-Duff operator.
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

## Phase 3 paths and affine transforms

A path borrows a typed command array. Initialize the descriptor with its
address, element capacity and a zero count. Reuse it by setting count to
zero. Neither a descriptor nor its views own memory.

```c
#include "miniskia.h"

ms_status draw_arch(ms_surface *dst, ms_edge *work, size_t capacity)
{
    ms_command commands[3];
    ms_path p = {commands, 3, 0};
    ms_status status = ms_move_to(&p, 0, 12);
    if (status == MS_OK)
        status = ms_cubic_to(&p, 0, -4, 24, -4, 24, 12);
    if (status == MS_OK)
        status = ms_close(&p);
    ms_path_view shape = {&p, ms_identity(), MS_NONZERO};
    if (status == MS_OK)
        status = ms_translate(&shape.matrix, 8, 8);
    if (status != MS_OK)
        return status;
    ms_style fill = {0xff4080d0u, MS_SRC_OVER, 0, 1, NULL};
    return ms_fill_path(dst, &shape, fill, NULL, NULL, work, capacity);
}
```

Use an initialized destination and a disjoint workspace such as 128
`ms_edge` elements for this example. Capacities count elements, not bytes.

| Call | Contract |
|---|---|
| `ms_move_to` | Begin a new contour. A preceding open contour closes during fill. |
| `ms_line_to`, `ms_quad_to`, `ms_cubic_to` | Append a line, quadratic or cubic to an open contour. Controls precede the endpoint. |
| `ms_close` | End the current contour. Begin the next one with a move. The last open contour closes implicitly on fill. |
| `ms_identity`, `ms_concat` | Start with the identity and postmultiply by a supplied affine matrix. |
| `ms_translate`, `ms_scale`, `ms_rotate` | Postmultiply by translation, independent axis scales or rotation in degrees around the origin. Positive rotation is clockwise with Y down. |
| `ms_map_point` | Apply the matrix to one point. Given fields a, b, c, d, tx, ty, the result is (a·x + c·y + tx, b·x + d·y + ty). |
| `ms_fill_path` | Fill the shape using the Phase 2 color, operator and AA flag. Width must be zero. The two optional arguments after style are a device-space rectangular clip and a second path view for intersection. |

Each view supplies a path, a matrix and either MS_NONZERO or MS_EVEN_ODD.
Initialize the matrix explicitly. A zero matrix collapses the shape. Calling
translate then scale applies the scale first to each point. Input paths
remain unchanged. The mask has its own transform and winding rule. Reusing
the same view for both is valid and uses edge space for two copies. Empty
masks suppress the draw. A single path mask applies only to this fill.
There is no persistent clip stack, path stroker, perspective or Boolean
path construction.

### Bounds and failure behavior

* Supply live, correctly aligned arrays and truthful capacities. Keep the
  destination pixels, path storage and scratch separate. All views, commands
  and descriptors must remain valid and unchanged for the duration of a draw.
  No memory is retained after return.
* Command capacity is limited to 1,024 per path and scratch to 4,096
  nonhorizontal edges total, including closing edges and both paths.
  MS_NOMEM means the provided command or edge array was too small.
  Failed appends preserve the count. Failed fills preserve destination pixels
  but can overwrite workspace. Increase the supplied capacity up to the limit
  and retry, or simplify the geometry.
* Coordinates and transformed control points must be finite within ±16,384.
  The matrix component limit is ±65,536 and rotation accepts ±360,000 degrees.
  Out-of-range values, excessive capacities and subdivision depth exhaustion
  return MS_RANGE. Invalid command sequences, missing buffers, unsupported
  styles and invalid rules return MS_INVALID. Detected overlap returns MS_ALIAS.
* Flattening operates after transformation, splitting at one half until
  control points lie within 1/32 pixel of the corresponding chord controls.
  The depth limit is 12. Edge endpoints round to 1/256 pixel. Horizontal
  edges are ignored. A crossing includes the lower numeric Y and excludes
  the higher one. A sample exactly at a crossing uses the winding to its
  right. The same 4×4 grid is used for the shape and optional mask.

## Phase 4 paints and images

Recompile all callers. The appended ms_style.paint pointer changes the
structure layout. Zero-initialize styles or use designated initializers.
NULL selects the existing straight ARGB color. A paint replaces that color
on all primitives and path fills. Explicitly set opacity to 255 for full
strength. The paint and stop array are borrowed for the draw and must be
disjoint from destination pixels and path scratch.

```c
ms_status draw_band(ms_surface *dst)
{
    const ms_stop stops[] = {{0, 0xff204080u}, {1, 0xff40e0c0u}};
    ms_paint paint = {
        .kind = MS_LINEAR, .opacity = 220,
        .gradient = {.start = {0, 0}, .end = {128, 0}, .stops = stops, .count = 2}
    };
    ms_style style = {.op = MS_SRC_OVER, .antialias = 1, .paint = &paint};
    return ms_draw_round_rect(dst, (ms_rect){0, 0, 128, 32}, 8, style, NULL);
}
```

* MS_SOLID uses paint.solid. MS_LINEAR projects pixel centers onto the
  nonzero start-to-end vector. MS_RADIAL uses start as center and a
  positive radius up to 16384. Coordinates use device space within ±16384.
  Path transforms affect geometry only.
* Supply 2–64 finite, nondecreasing stop offsets in [0,1]. Samples clamp
  to the gradient interval. Endpoint colors extend to the first and last
  stops. At equal offsets the last matching stop wins. Colors interpolate
  as premultiplied bytes without gamma conversion.
* Opacity scales all premultiplied channels before blending. Coverage
  interpolates the blended result with the original destination. Zero
  opacity under MS_SRC replaces covered pixels with transparent black.
* Blits, paints and images support MS_CLEAR, MS_SRC, MS_DST, MS_XOR
  and both MS_SRC_ and MS_DST_ variants of OVER, IN, OUT and ATOP.
  OVER uses the Phase 1 integer rule in either direction. Other weighted
  modes round the combined numerator once after division by 255.
* `ms_draw_image(dst, bounds, src, crop, filter, opacity, op, clip)` maps
  a nonempty in-bounds PM32 crop onto integer destination bounds. Each
  extent is limited to 8192. Empty destination bounds draw nothing.
  The optional rectangular clip preserves the original sampling transform.
  MS_NEAREST breaks exact ties toward the upper or left texel. MS_BILINEAR
  clamps four taps to the crop and rounds once after both axes.
  Overlapping surfaces are rejected. No file decoding or mipmaps are provided.
