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

#endif
