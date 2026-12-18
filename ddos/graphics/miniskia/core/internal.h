/* SPDX-License-Identifier: Apache-2.0 AND BSD-3-Clause */
/* Adapted from SkImageInfo.cpp, SkSafeMath.h and SkColorPriv.h.
 * Copyright 2010 Google Inc.
 * Copyright 2017 Google LLC
 * Copyright 2006 The Android Open Source Project
 * See UPSTREAM.md and LICENSES/Skia.txt.
 */
#ifndef MINISKIA_INTERNAL_H
#define MINISKIA_INTERNAL_H

#include "miniskia.h"

/* Byte pitch may include padding. The last row need only hold active pixels. */
static inline ms_status extent(int32_t w, int32_t h, size_t stride, size_t *bytes)
{
    if (w <= 0 || h <= 0 || w > INT32_MAX / 4)
        return MS_RANGE;
    size_t row = (size_t)w * 4;
    if (stride < row || stride > INT32_MAX || (size_t)(h - 1) > (INT32_MAX - row) / stride)
        return MS_RANGE;
    *bytes = (size_t)(h - 1) * stride + row;
    return MS_OK;
}

static inline ms_status validate(const ms_surface *s, size_t *bytes)
{
    if (!s || !s->pixels)
        return MS_INVALID;
    if (extent(s->width, s->height, s->stride, bytes) != MS_OK ||
        *bytes > s->capacity || *bytes - 1 > UINTPTR_MAX - (uintptr_t)s->pixels)
        return MS_RANGE;
    return MS_OK;
}

static inline unsigned char *pixel(const ms_surface *s, int32_t x, int32_t y)
{
    return s->pixels + (size_t)y * s->stride + (size_t)x * 4;
}

static inline unsigned over_channel(unsigned src, unsigned dst, unsigned scale)
{
    unsigned value = src + ((dst * scale) >> 8);
    return value > 255 ? 255 : value;
}

static inline int overlaps(const void *a, size_t na, const void *b, size_t nb)
{
    uintptr_t x = (uintptr_t)a, y = (uintptr_t)b;
    return x <= y ? y - x < na : x - y < nb;
}

static inline int valid_op(ms_op op)
{
    return (unsigned)op <= MS_XOR;
}

static inline ms_pm32 read_pm(const unsigned char *p)
{
    return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

void ms_composite(unsigned char *dst, ms_pm32 src, ms_op op, unsigned hits);
ms_pm32 ms_modulate(ms_pm32 src, uint8_t opacity);
ms_status ms_check_paint(const ms_paint *paint, const ms_surface *dst, size_t bytes,
                         const void *work, size_t scratch);
ms_pm32 ms_sample_paint(const ms_paint *paint, int x, int y);

static inline void shade(unsigned char *d, ms_pm32 color, ms_style style, int x, int y, unsigned hits)
{
    if (style.paint)
        color = ms_sample_paint(style.paint, x, y);
    ms_composite(d, color, style.op, hits);
}

static inline int valid_point(ms_point p)
{
    return p.x >= -MS_COORD_LIMIT && p.x <= MS_COORD_LIMIT &&
           p.y >= -MS_COORD_LIMIT && p.y <= MS_COORD_LIMIT;
}

static inline int valid_matrix(ms_matrix m)
{
    return m.a >= -65536 && m.a <= 65536 && m.b >= -65536 && m.b <= 65536 &&
           m.c >= -65536 && m.c <= 65536 && m.d >= -65536 && m.d <= 65536 &&
           m.tx >= -65536 && m.tx <= 65536 && m.ty >= -65536 && m.ty <= 65536;
}

#endif
