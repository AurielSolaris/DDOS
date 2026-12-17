/* SPDX-License-Identifier: Apache-2.0 AND BSD-3-Clause */
/* Adapted from SkScan.cpp, SkScan_Hairline.cpp and SkRRect.cpp.
 * Copyright 2006 The Android Open Source Project
 * Copyright 2012 Google Inc.
 * See UPSTREAM.md and LICENSES/Skia.txt.
 */
#include "internal.h"

/* Eighth-pixel units make both half strokes and 4x4 sample centers exact.
 * Widen before scaling so clipping also works near INT32_MIN/MAX. */
typedef struct {
    int64_t left, top, right, bottom;
    int32_t rx, ry;
} box;

typedef struct {
    int64_t x, y;
    int32_t dx, dy, radius;
} segment;

static int64_t smaller(int64_t a, int64_t b) { return a < b ? a : b; }

static int64_t square(int64_t x) { return x * x; }

/* Signed distances from the nearest sides. A zero radius means square
 * corners. With radii <= 40960, the sum of products fits signed 64 bits. */
static int contains(const box *b, int64_t x, int64_t y)
{
    if (x < b->left || y < b->top || x >= b->right || y >= b->bottom) return 0;
    int64_t u = b->rx - smaller(x - b->left, b->right - x);
    int64_t v = b->ry - smaller(y - b->top, b->bottom - y);
    if (u <= 0 || v <= 0) return 1;
    return square(u * b->ry) + square(v * b->rx) <= square((int64_t)b->rx * b->ry);
}

static int on_line(const segment *line, int64_t x, int64_t y)
{
    int64_t u = x - line->x, v = y - line->y;
    int64_t length2 = square(line->dx) + square(line->dy);
    int64_t projection = u * line->dx + v * line->dy;
    int64_t radius2 = square(line->radius);
    if (projection <= 0) return square(u) + square(v) <= radius2;
    if (projection >= length2) return square(u - line->dx) + square(v - line->dy) <= radius2;

    /* radius <= 8192 and each delta <= 65536. Larger cross products
     * cannot hit and must be rejected before squaring. */
    int64_t cross = u * line->dy - v * line->dx;
    return cross >= -INT32_MAX && cross <= INT32_MAX && square(cross) <= radius2 * length2;
}

static void composite(unsigned char *d, ms_pm32 src, ms_op op, unsigned hits)
{
    unsigned scale = 256u - (src >> 24);
    for (int i = 0; i < 4; ++i) {
        unsigned value = (src >> (8 * i)) & 255;
        if (op == MS_SRC_OVER) value = over_channel(value, d[i], scale);
        d[i] = hits == 16 ? value : (value * hits + d[i] * (16 - hits) + 8) >> 4;
    }
}

static ms_status prepare(ms_surface *dst, ms_style style, const ms_rect *clip, ms_rect *area)
{
    size_t bytes;
    ms_status status = validate(dst, &bytes);
    if (status != MS_OK) return status;
    if (style.op != MS_SRC && style.op != MS_SRC_OVER) return MS_INVALID;
    if (style.width < 0 || style.width > MS_MAX_STROKE) return MS_RANGE;
    *area = (ms_rect){0, 0, dst->width, dst->height};
    if (clip) return ms_clip(area, *area, *clip);
    return MS_OK;
}

/* The clip is already inside the surface. Restrict work to the outer
 * envelope without moving the geometry or introducing artificial caps. */
static void raster(ms_surface *dst, ms_rect area, ms_style style, const box *outer, const box *inner,
                   const segment *line)
{
    int64_t left = outer->left / 8, top = outer->top / 8;
    int64_t right = (outer->right + 7) / 8, bottom = (outer->bottom + 7) / 8;
    if (right <= area.left || bottom <= area.top || left >= area.right || top >= area.bottom) return;
    if (area.left < left) area.left = (int32_t)left;
    if (area.top < top) area.top = (int32_t)top;
    if (area.right > right) area.right = (int32_t)right;
    if (area.bottom > bottom) area.bottom = (int32_t)bottom;

    ms_pm32 src = ms_premultiply(style.color);
    int step = style.antialias ? 2 : 8;
    for (int32_t y = area.top; y < area.bottom; ++y) {
        unsigned char *d = pixel(dst, area.left, y);
        for (int32_t x = area.left; x < area.right; ++x, d += 4) {
            unsigned hits = 0;
            for (int j = step / 2; j < 8; j += step) {
                for (int i = step / 2; i < 8; i += step) {
                    int64_t u = (int64_t)x * 8 + i, v = (int64_t)y * 8 + j;
                    if (line)
                        hits += on_line(line, u, v);
                    else
                        hits += contains(outer, u, v) && (!inner || !contains(inner, u, v));
                }
            }
            if (hits) composite(d, src, style.op, style.antialias ? hits : 16);
        }
    }
}

static ms_status closed(ms_surface *dst, int64_t l, int64_t t, int64_t r, int64_t b, int32_t radius,
                        int oval, ms_style style, const ms_rect *clip)
{
    ms_rect area;
    ms_status status = prepare(dst, style, clip, &area);
    if (status != MS_OK) return status;
    if (radius < 0) return MS_RANGE;
    if (l >= r || t >= b) return MS_OK;
    if ((oval || radius) && (r - l > MS_MAX_EXTENT || b - t > MS_MAX_EXTENT)) return MS_RANGE;
    int32_t rx = 0, ry = 0;
    if (oval) {
        rx = (int32_t)(r - l) * 4;
        ry = (int32_t)(b - t) * 4;
    } else if (radius) {
        rx = ry = (int32_t)smaller((int64_t)radius * 8, smaller(r - l, b - t) * 4);
    }
    int32_t half = style.width * 4;
    box outer = {l * 8 - half, t * 8 - half,       r * 8 + half,
                 b * 8 + half, rx ? rx + half : 0, ry ? ry + half : 0};
    box inner = {l * 8 + half,
                 t * 8 + half,
                 r * 8 - half,
                 b * 8 - half,
                 rx > half ? rx - half : 0,
                 ry > half ? ry - half : 0};
    raster(dst, area, style, &outer, half ? &inner : NULL, NULL);
    return MS_OK;
}

ms_status ms_draw_rect(ms_surface *dst, ms_rect b, ms_style style, const ms_rect *clip)
{
    return closed(dst, b.left, b.top, b.right, b.bottom, 0, 0, style, clip);
}

ms_status ms_draw_round_rect(ms_surface *dst, ms_rect b, int32_t radius, ms_style style,
                             const ms_rect *clip)
{
    return closed(dst, b.left, b.top, b.right, b.bottom, radius, 0, style, clip);
}

ms_status ms_draw_ellipse(ms_surface *dst, ms_rect b, ms_style style, const ms_rect *clip)
{
    return closed(dst, b.left, b.top, b.right, b.bottom, 0, 1, style, clip);
}

ms_status ms_draw_circle(ms_surface *dst, int32_t cx, int32_t cy, int32_t radius, ms_style style,
                         const ms_rect *clip)
{
    int64_t x = cx, y = cy;
    return closed(dst, x - radius, y - radius, x + radius, y + radius, radius, 1, style, clip);
}

ms_status ms_draw_line(ms_surface *dst, int32_t x0, int32_t y0, int32_t x1, int32_t y1, ms_style style,
                       const ms_rect *clip)
{
    ms_rect area;
    ms_status status = prepare(dst, style, clip, &area);
    if (status != MS_OK) return status;
    int64_t dx = (int64_t)x1 - x0, dy = (int64_t)y1 - y0;
    if (!style.width || dx < -MS_MAX_EXTENT || dx > MS_MAX_EXTENT || dy < -MS_MAX_EXTENT ||
        dy > MS_MAX_EXTENT)
        return MS_RANGE;
    int bias = (style.width & 1) * 4;
    int radius = style.width * 4;
    segment line = {(int64_t)x0 * 8 + bias, (int64_t)y0 * 8 + bias, (int32_t)dx * 8, (int32_t)dy * 8,
                    radius};
    box bounds = {smaller(x0, x1) * 8 + bias - radius,
                  smaller(y0, y1) * 8 + bias - radius,
                  (x0 > x1 ? (int64_t)x0 : x1) * 8 + bias + radius,
                  (y0 > y1 ? (int64_t)y0 : y1) * 8 + bias + radius,
                  0,
                  0};
    raster(dst, area, style, &bounds, NULL, &line);
    return MS_OK;
}
