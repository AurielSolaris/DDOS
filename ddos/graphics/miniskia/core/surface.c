/* SPDX-License-Identifier: Apache-2.0 AND BSD-3-Clause */
/*
 * Adapted from Skia SkImageInfo.cpp, SkSafeMath.h, SkRect.cpp, SkPixmap.cpp,
 * SkColorPriv.h, SkMath.h and SkRectMemcpy.h. See UPSTREAM.md and LICENSES/Skia.txt.
 * Copyright 2006 The Android Open Source Project
 * Copyright 2010 Google Inc.
 * Copyright 2015 Google Inc.
 * Copyright 2017 Google LLC
 * Copyright 2023 Google LLC
 */
#include "internal.h"

ms_status ms_wrap(ms_surface *out, void *data, size_t bytes,
                  int32_t w, int32_t h, size_t stride)
{
    if (!out || out->pixels)
        return MS_INVALID;
    ms_surface view = {data, bytes, stride, w, h, NULL, NULL};
    size_t size;
    ms_status status = validate(&view, &size);
    if (status != MS_OK)
        return status;
    if (overlaps(data, size, out, sizeof *out))
        return MS_ALIAS;
    *out = view;
    return MS_OK;
}

ms_status ms_create(ms_surface *out, int32_t w, int32_t h, ms_allocator a)
{
    if (!out || out->pixels || !a.alloc || !a.release)
        return MS_INVALID;
    if (w <= 0 || w > INT32_MAX / 4)
        return MS_RANGE;
    size_t size, stride = (size_t)w * 4;
    if (extent(w, h, stride, &size) != MS_OK)
        return MS_RANGE;
    unsigned char *data = a.alloc(a.ctx, size);
    if (!data)
        return MS_NOMEM;
    for (size_t i = 0; i < size; ++i)
        data[i] = 0;
    *out = (ms_surface){data, size, stride, w, h, a.ctx, a.release};
    return MS_OK;
}

void ms_destroy(ms_surface *s)
{
    if (!s)
        return;
    ms_surface old = *s;
    *s = (ms_surface){0};
    if (old.release)
        old.release(old.ctx, old.pixels);
}

static unsigned premul(unsigned c, unsigned a)
{
    unsigned product = (c & 255u) * a + 128;
    return (product + (product >> 8)) >> 8;
}

ms_pm32 ms_premultiply(ms_argb straight)
{
    unsigned a = straight >> 24;
    return (straight & 0xff000000u) | (premul(straight >> 16, a) << 16) |
           (premul(straight >> 8, a) << 8) | premul(straight, a);
}

ms_status ms_clip(ms_rect *out, ms_rect a, ms_rect b)
{
    if (!out)
        return MS_INVALID;
    if (a.left < b.left) a.left = b.left;
    if (a.top < b.top) a.top = b.top;
    if (a.right > b.right) a.right = b.right;
    if (a.bottom > b.bottom) a.bottom = b.bottom;
    *out = a.left < a.right && a.top < a.bottom ? a : (ms_rect){0};
    return MS_OK;
}

ms_status ms_clear(ms_surface *dst, ms_argb straight)
{
    size_t size;
    ms_status status = validate(dst, &size);
    if (status != MS_OK)
        return status;
    ms_pm32 color = ms_premultiply(straight);
    for (int32_t y = 0; y < dst->height; ++y) {
        unsigned char *p = pixel(dst, 0, y);
        for (int32_t x = 0; x < dst->width; ++x, p += 4) {
            p[0] = color;
            p[1] = color >> 8;
            p[2] = color >> 16;
            p[3] = color >> 24;
        }
    }
    return MS_OK;
}

/* Intersect the source interval with the destination projected into source
 * coordinates. Narrow only when the surviving interval fits both images. */
static int32_t clip_axis(int32_t *start, int32_t end, int32_t src_limit,
                         int32_t *pos, int32_t dst_limit)
{
    int64_t offset = (int64_t)*pos - *start;
    int64_t lo = *start < 0 ? 0 : *start;
    int64_t hi = end < src_limit ? end : src_limit;
    if (lo < -offset) lo = -offset;
    if (hi > dst_limit - offset) hi = dst_limit - offset;
    if (lo >= hi)
        return 0;
    *start = (int32_t)lo;
    *pos = (int32_t)(lo + offset);
    return (int32_t)(hi - lo);
}

ms_status ms_blit(ms_surface *dst, int32_t x, int32_t y,
                  const ms_surface *src, ms_rect area, ms_op op)
{
    if (!valid_op(op))
        return MS_INVALID;
    size_t sn, dn;
    ms_status status = validate(src, &sn);
    if (status != MS_OK)
        return status;
    status = validate(dst, &dn);
    if (status != MS_OK)
        return status;
    int32_t w = clip_axis(&area.left, area.right, src->width, &x, dst->width);
    int32_t h = clip_axis(&area.top, area.bottom, src->height, &y, dst->height);
    if (!w || !h)
        return MS_OK;
    if (overlaps(src->pixels, sn, dst->pixels, dn) ||
        overlaps(src, sizeof *src, dst->pixels, dn))
        return MS_ALIAS;
    for (int32_t row = 0; row < h; ++row) {
        const unsigned char *s = pixel(src, area.left, area.top + row);
        unsigned char *d = pixel(dst, x, y + row);
        if (op == MS_SRC) {
            for (int32_t i = 0; i < w * 4; ++i)
                d[i] = s[i];
        } else if (op == MS_SRC_OVER) {
            /* Keep the original full-coverage byte loop for unscaled rows. */
            for (int32_t i = 0; i < w; ++i, s += 4, d += 4) {
                unsigned scale = 256u - s[3];
                for (int c = 0; c < 4; ++c)
                    d[c] = over_channel(s[c], d[c], scale);
            }
        } else {
            for (int32_t i = 0; i < w; ++i, s += 4, d += 4)
                ms_composite(d, read_pm(s), op, 16);
        }
    }
    return MS_OK;
}

ms_status ms_export(const ms_surface *src, ms_rect area, void *out,
                    size_t bytes, size_t stride, ms_output format)
{
    if (!out || (format != MS_BGRX8 && format != MS_RGBX8))
        return MS_INVALID;
    size_t sn, dn;
    ms_status status = validate(src, &sn);
    if (status != MS_OK)
        return status;
    ms_clip(&area, area, (ms_rect){0, 0, src->width, src->height});
    if (!area.right)
        return MS_OK;
    int32_t w = area.right - area.left, h = area.bottom - area.top;
    ms_surface dst = {out, bytes, stride, w, h, NULL, NULL};
    status = validate(&dst, &dn);
    if (status != MS_OK)
        return status;
    if (overlaps(src->pixels, sn, out, dn) || overlaps(src, sizeof *src, out, dn))
        return MS_ALIAS;
    int blue = format == MS_BGRX8 ? 0 : 2;
    for (int32_t row = 0; row < h; ++row) {
        const unsigned char *s = pixel(src, area.left, area.top + row);
        unsigned char *d = pixel(&dst, 0, row);
        for (int32_t i = 0; i < w; ++i, s += 4, d += 4) {
            d[blue] = s[0];
            d[1] = s[1];
            d[2 - blue] = s[2];
            d[3] = 0;
        }
    }
    return MS_OK;
}
