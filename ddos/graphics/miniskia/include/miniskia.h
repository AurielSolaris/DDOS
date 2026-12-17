/* SPDX-License-Identifier: Apache-2.0 */
/* See API.md for byte layout, lifetime and clipping contracts. */
#ifndef MINISKIA_H
#define MINISKIA_H

#include <stddef.h>
#include <stdint.h>

typedef uint32_t ms_argb;
typedef uint32_t ms_pm32;
typedef struct { int32_t left, top, right, bottom; } ms_rect;
typedef enum { MS_OK, MS_INVALID, MS_RANGE, MS_NOMEM, MS_ALIAS } ms_status;
typedef enum { MS_SRC, MS_SRC_OVER } ms_op;
typedef enum { MS_BGRX8, MS_RGBX8 } ms_output;
typedef struct {
    void *ctx;
    void *(*alloc)(void *, size_t);
    void (*release)(void *, void *);
} ms_allocator;
/* Zero initialize. Do not copy a live descriptor. */
typedef struct {
    unsigned char *pixels;
    size_t capacity, stride;
    int32_t width, height;
    void *ctx;
    void (*release)(void *, void *);
} ms_surface;

ms_pm32 ms_premultiply(ms_argb straight);
ms_status ms_wrap(ms_surface *out, void *data, size_t bytes,
                  int32_t w, int32_t h, size_t stride);
ms_status ms_create(ms_surface *out, int32_t w, int32_t h, ms_allocator a);
void ms_destroy(ms_surface *s);
ms_status ms_clip(ms_rect *out, ms_rect a, ms_rect b);
ms_status ms_clear(ms_surface *dst, ms_argb straight);
ms_status ms_blit(ms_surface *dst, int32_t x, int32_t y,
                  const ms_surface *src, ms_rect area, ms_op op);
ms_status ms_export(const ms_surface *src, ms_rect area, void *out,
                    size_t bytes, size_t stride, ms_output format);

/* Integer pixel geometry. Zero width fills closed shapes, lines require
 * positive width. A NULL clip selects the whole destination. */
typedef struct {
    ms_argb color;
    ms_op op;
    int32_t width;
    int antialias;
} ms_style;

enum { MS_MAX_EXTENT = 8192, MS_MAX_STROKE = 2048 };

ms_status ms_draw_rect(ms_surface *dst, ms_rect bounds, ms_style style, const ms_rect *clip);
ms_status ms_draw_round_rect(ms_surface *dst, ms_rect bounds, int32_t radius,
                             ms_style style, const ms_rect *clip);
ms_status ms_draw_ellipse(ms_surface *dst, ms_rect bounds, ms_style style, const ms_rect *clip);
ms_status ms_draw_circle(ms_surface *dst, int32_t cx, int32_t cy, int32_t radius,
                         ms_style style, const ms_rect *clip);
ms_status ms_draw_line(ms_surface *dst, int32_t x0, int32_t y0, int32_t x1, int32_t y1,
                       ms_style style, const ms_rect *clip);

#endif
