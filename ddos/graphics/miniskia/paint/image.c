/* SPDX-License-Identifier: Apache-2.0 AND BSD-3-Clause */
/* Adapted from SkImageShader.cpp and SkRasterPipeline_opts.h.
 * Copyright 2015 Google Inc.
 * Copyright 2018 Google LLC
 * See UPSTREAM.md and LICENSES/Skia.txt.
 */
#include "internal.h"

typedef struct {
    int lo, hi;
    unsigned weight, denominator;
} axis;

/* Map a destination pixel center into the original crop, before clipping.
 * With extents <= 8192 all axis calculations fit signed 32 bits. */
static axis map_axis(int index, int size, int origin, int extent, ms_filter filter)
{
    int n = (2 * index + 1) * extent, d = 2 * size;
    if (filter == MS_NEAREST) {
        int pos = origin + (n - 1) / d;
        return (axis){pos, pos, 0, 1};
    }
    n -= size;
    if (n <= 0)
        return (axis){origin, origin, 0, 1};
    int lo = origin + n / d;
    int hi = lo < origin + extent - 1 ? lo + 1 : lo;
    return (axis){lo, hi, (unsigned)(n % d), (unsigned)d};
}

static ms_pm32 sample(const ms_surface *src, axis x, axis y)
{
    const unsigned char *a = pixel(src, x.lo, y.lo);
    if (!x.weight && !y.weight)
        return read_pm(a);
    const unsigned char *b = pixel(src, x.hi, y.lo);
    const unsigned char *c = pixel(src, x.lo, y.hi);
    const unsigned char *d = pixel(src, x.hi, y.hi);
    unsigned left = x.denominator - x.weight, top = y.denominator - y.weight;
    unsigned total = x.denominator * y.denominator;
    ms_pm32 color = 0;
    for (unsigned i = 0; i < 4; ++i) {
        unsigned upper = a[i] * left + b[i] * x.weight;
        unsigned lower = c[i] * left + d[i] * x.weight;
        /* Preserve exact integer weights through both axes. The largest
         * numerator fits in 36 bits, exactly representable by double. */
        double sum = (double)upper * top + (double)lower * y.weight;
        color |= (uint32_t)((sum + total / 2) / total) << (8 * i);
    }
    return color;
}

ms_status ms_draw_image(ms_surface *dst, ms_rect bounds, const ms_surface *src, ms_rect crop,
                        ms_filter filter, uint8_t opacity, ms_op op, const ms_rect *clip)
{
    if (!valid_op(op) || (filter != MS_NEAREST && filter != MS_BILINEAR))
        return MS_INVALID;
    size_t sn, dn;
    ms_status status = validate(src, &sn);
    if (status != MS_OK)
        return status;
    status = validate(dst, &dn);
    if (status != MS_OK)
        return status;
    if (crop.left < 0 || crop.top < 0 || crop.right > src->width || crop.bottom > src->height ||
        crop.left >= crop.right || crop.top >= crop.bottom)
        return MS_RANGE;
    int sw = crop.right - crop.left, sh = crop.bottom - crop.top;
    int64_t dw = (int64_t)bounds.right - bounds.left, dh = (int64_t)bounds.bottom - bounds.top;
    if (dw <= 0 || dh <= 0)
        return MS_OK;
    if (sw > MS_MAX_EXTENT || sh > MS_MAX_EXTENT || dw > MS_MAX_EXTENT || dh > MS_MAX_EXTENT)
        return MS_RANGE;
    ms_rect area;
    ms_clip(&area, bounds, (ms_rect){0, 0, dst->width, dst->height});
    if (clip)
        ms_clip(&area, area, *clip);
    if (!area.right)
        return MS_OK;
    if (overlaps(src->pixels, sn, dst->pixels, dn) || overlaps(src, sizeof *src, dst->pixels, dn))
        return MS_ALIAS;
    for (int y = area.top; y < area.bottom; ++y) {
        axis sy = map_axis(y - bounds.top, (int)dh, crop.top, sh, filter);
        unsigned char *d = pixel(dst, area.left, y);
        for (int x = area.left; x < area.right; ++x, d += 4) {
            axis sx = map_axis(x - bounds.left, (int)dw, crop.left, sw, filter);
            ms_composite(d, ms_modulate(sample(src, sx, sy), opacity), op, 16);
        }
    }
    return MS_OK;
}
