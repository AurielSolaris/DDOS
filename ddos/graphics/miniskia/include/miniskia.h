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
typedef enum {
    MS_SRC, MS_SRC_OVER, MS_CLEAR, MS_DST, MS_DST_OVER, MS_SRC_IN, MS_DST_IN,
    MS_SRC_OUT, MS_DST_OUT, MS_SRC_ATOP, MS_DST_ATOP, MS_XOR
} ms_op;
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

typedef struct { float x, y; } ms_point;
typedef struct { float offset; ms_argb color; } ms_stop;
enum { MS_MAX_STOPS = 64 };
typedef enum { MS_SOLID, MS_LINEAR, MS_RADIAL } ms_paint_kind;
typedef struct {
    ms_point start, end; /* start is the center for radial gradients */
    float radius;
    const ms_stop *stops;
    size_t count;
} ms_gradient;
typedef struct {
    ms_paint_kind kind;
    uint8_t opacity;
    union { ms_argb solid; ms_gradient gradient; };
} ms_paint;

typedef enum { MS_NEAREST, MS_BILINEAR } ms_filter;
ms_status ms_draw_image(ms_surface *dst, ms_rect bounds, const ms_surface *src, ms_rect crop,
                        ms_filter filter, uint8_t opacity, ms_op op, const ms_rect *clip);

/* Integer pixel geometry. Zero width fills closed shapes, lines require
 * positive width. A NULL clip selects the whole destination. */
typedef struct {
    ms_argb color;
    ms_op op;
    int32_t width;
    int antialias;
    const ms_paint *paint; /* NULL uses color, otherwise paint replaces color */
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

/* Caller-owned path commands and transient fill workspace. */
enum { MS_MAX_COMMANDS = 1024, MS_MAX_EDGES = 4096, MS_COORD_LIMIT = 16384 };
typedef struct { float a, b, c, d, tx, ty; } ms_matrix;
typedef enum { MS_MOVE, MS_LINE, MS_QUAD, MS_CUBIC, MS_CLOSE } ms_verb;
typedef struct { ms_verb verb; ms_point points[3]; } ms_command;
typedef struct { ms_command *commands; size_t capacity, count; } ms_path;
typedef enum { MS_NONZERO, MS_EVEN_ODD } ms_fill_rule;
typedef struct {
    const ms_path *path;
    ms_matrix matrix;
    ms_fill_rule rule;
} ms_path_view;
typedef struct { int32_t x0, y0, x1, y1; } ms_edge;

ms_matrix ms_identity(void);
ms_status ms_concat(ms_matrix *m, ms_matrix rhs);
ms_status ms_translate(ms_matrix *m, float dx, float dy);
ms_status ms_scale(ms_matrix *m, float sx, float sy);
ms_status ms_rotate(ms_matrix *m, float degrees);
ms_status ms_map_point(ms_point *out, ms_matrix m, ms_point p);

ms_status ms_move_to(ms_path *path, float x, float y);
ms_status ms_line_to(ms_path *path, float x, float y);
ms_status ms_quad_to(ms_path *path, float cx, float cy, float x, float y);
ms_status ms_cubic_to(ms_path *path, float ax, float ay, float bx, float by, float x, float y);
ms_status ms_close(ms_path *path);

/* Open contours close implicitly. Both clips are optional intersections.
 * Width must be zero. Work is scratch for both paths and is never retained. */
ms_status ms_fill_path(ms_surface *dst, const ms_path_view *shape, ms_style style,
                       const ms_rect *clip, const ms_path_view *mask,
                       ms_edge *work, size_t capacity);

#endif
