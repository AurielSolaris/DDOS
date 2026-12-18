/* SPDX-License-Identifier: Apache-2.0 AND BSD-3-Clause */
/* Adapted from SkPathBuilder.cpp, SkGeometry.cpp and SkScan_Path.cpp.
 * Copyright 2015 Google Inc.
 * Copyright 2006 The Android Open Source Project
 * See UPSTREAM.md and LICENSES/Skia.txt.
 */
#include "internal.h"

static ms_status check_path(const ms_path *p)
{
    if (!p || !p->commands || p->count > p->capacity)
        return MS_INVALID;
    if (p->capacity > MS_MAX_COMMANDS)
        return MS_RANGE;
    size_t bytes = p->capacity * sizeof(ms_command);
    if (bytes && bytes - 1 > UINTPTR_MAX - (uintptr_t)p->commands)
        return MS_RANGE;
    if (bytes && overlaps(p, sizeof *p, p->commands, bytes))
        return MS_ALIAS;
    return MS_OK;
}

static int point_count(ms_verb verb)
{
    switch (verb) {
    case MS_CLOSE:
        return 0;
    case MS_MOVE:
    case MS_LINE:
        return 1;
    case MS_QUAD:
        return 2;
    case MS_CUBIC:
        return 3;
    default:
        return -1;
    }
}

static ms_status append(ms_path *p, ms_verb verb, const ms_point *points)
{
    ms_status status = check_path(p);
    if (status != MS_OK)
        return status;
    if (verb != MS_MOVE && (!p->count || p->commands[p->count - 1].verb == MS_CLOSE))
        return MS_INVALID;
    int n = point_count(verb);
    for (int i = 0; i < n; ++i)
        if (!valid_point(points[i]))
            return MS_RANGE;
    if (p->count == p->capacity)
        return MS_NOMEM;
    ms_command *command = &p->commands[p->count++];
    command->verb = verb;
    for (int i = 0; i < n; ++i)
        command->points[i] = points[i];
    return MS_OK;
}

ms_status ms_move_to(ms_path *p, float x, float y) { return append(p, MS_MOVE, (ms_point[]){{x, y}}); }

ms_status ms_line_to(ms_path *p, float x, float y) { return append(p, MS_LINE, (ms_point[]){{x, y}}); }

ms_status ms_quad_to(ms_path *p, float cx, float cy, float x, float y)
{
    return append(p, MS_QUAD, (ms_point[]){{cx, cy}, {x, y}});
}

ms_status ms_cubic_to(ms_path *p, float ax, float ay, float bx, float by, float x, float y)
{
    return append(p, MS_CUBIC, (ms_point[]){{ax, ay}, {bx, by}, {x, y}});
}

ms_status ms_close(ms_path *p) { return append(p, MS_CLOSE, NULL); }

typedef struct {
    ms_edge *edges;
    size_t count, capacity;
} edge_list;

static int32_t fixed(float x) { return (int32_t)(x * 256 + (x < 0 ? -0.5f : 0.5f)); }

static ms_status add_edge(edge_list *list, ms_point a, ms_point b)
{
    int32_t y0 = fixed(a.y), y1 = fixed(b.y);
    if (y0 == y1)
        return MS_OK;
    if (list->count == list->capacity)
        return MS_NOMEM;
    list->edges[list->count++] = (ms_edge){fixed(a.x), y0, fixed(b.x), y1};
    return MS_OK;
}

/* Compare the control polygon with the chord expressed in the same
 * Bernstein basis. This also detects collinear overshoot and closed loops. */
static int flat(const ms_point *p, int degree)
{
    for (int i = 1; i < degree; ++i) {
        float dx = degree * p[i].x - (degree - i) * p[0].x - i * p[degree].x;
        float dy = degree * p[i].y - (degree - i) * p[0].y - i * p[degree].y;
        if (dx * dx + dy * dy > degree * degree / 1024.0f)
            return 0;
    }
    return 1;
}

enum { MAX_DEPTH = 12 };
typedef struct {
    ms_point p[4];
    int depth;
} curve;

static ms_status flatten(edge_list *list, ms_point *p, int degree)
{
    curve pending[MAX_DEPTH];
    int depth = 0, count = 0;
    for (;;) {
        if (flat(p, degree)) {
            ms_status status = add_edge(list, p[0], p[degree]);
            if (status != MS_OK || !count)
                return status;
            const curve *right = &pending[--count];
            for (int i = 0; i <= degree; ++i)
                p[i] = right->p[i];
            depth = right->depth;
            continue;
        }
        if (depth == MAX_DEPTH)
            return MS_RANGE;
        /* De Casteljau at t=1/2. Store the right child, visit left first. */
        curve *right = &pending[count++];
        right->depth = ++depth;
        right->p[degree] = p[degree];
        for (int level = 1; level <= degree; ++level) {
            for (int i = degree; i >= level; --i) {
                p[i].x = (p[i - 1].x + p[i].x) * 0.5f;
                p[i].y = (p[i - 1].y + p[i].y) * 0.5f;
            }
            right->p[degree - level] = p[degree];
        }
    }
}

static ms_status build_edges(edge_list *list, const ms_path_view *view)
{
    const ms_path *path = view->path;
    ms_point start = {0, 0}, current = start;
    int open = 0;
    for (size_t i = 0; i < path->count; ++i) {
        const ms_command *cmd = &path->commands[i];
        int n = point_count(cmd->verb);
        if (n < 0 || (!open && cmd->verb != MS_MOVE))
            return MS_INVALID;
        ms_point p[4];
        p[0] = current;
        for (int j = 0; j < n; ++j) {
            ms_status status = ms_map_point(&p[j + 1], view->matrix, cmd->points[j]);
            if (status != MS_OK)
                return status;
        }
        if (cmd->verb == MS_MOVE || cmd->verb == MS_CLOSE) {
            if (open) {
                ms_status status = add_edge(list, current, start);
                if (status != MS_OK)
                    return status;
            }
            open = cmd->verb == MS_MOVE;
            if (open)
                current = start = p[1];
        } else {
            current = p[n];
            ms_status status = n == 1 ? add_edge(list, p[0], current) : flatten(list, p, n);
            if (status != MS_OK)
                return status;
        }
    }
    return open ? add_edge(list, current, start) : MS_OK;
}

/* Scan in bounded horizontal tiles. Each edge contributes a signed winding
 * change at the first sample on or to its right. Edges left of the tile
 * contribute at index zero so a tile does not need the preceding state. */
enum { TILE = 64, SAMPLES = TILE * 4 };

static void crossings(int16_t *delta, const ms_edge *edges, size_t count, int32_t x, int32_t y,
                      int step, int samples)
{
    for (size_t i = 0; i < count; ++i) {
        const ms_edge *e = &edges[i];
        int down = e->y0 < e->y1;
        int32_t low = down ? e->y0 : e->y1, high = down ? e->y1 : e->y0;
        if (y < low || y >= high)
            continue;
        int32_t left = down ? e->x0 : e->x1, right = down ? e->x1 : e->x0;
        int64_t dy = high - low;
        int64_t numerator = (int64_t)(right - left) * (y - low) + (left - x) * dy;
        int lo = 0, hi = samples;
        while (lo < hi) {
            int mid = (lo + hi) / 2;
            if (mid * step * dy < numerator)
                lo = mid + 1;
            else
                hi = mid;
        }
        if (lo < samples)
            delta[lo] += down ? 1 : -1;
    }
}

static int inside(int winding, ms_fill_rule rule)
{
    return rule == MS_NONZERO ? winding != 0 : (int)((unsigned)winding & 1);
}

static void scan_tile(unsigned char *dst, int x, int y, int width, const edge_list *list, size_t split,
                      ms_fill_rule rule, const ms_path_view *mask, ms_pm32 color, ms_style style)
{
    int grid = style.antialias ? 4 : 1;
    int step = 256 / grid, samples = width * grid;
    unsigned char hits[TILE];
    int16_t shape_delta[SAMPLES], mask_delta[SAMPLES];
    for (int i = 0; i < width; ++i)
        hits[i] = 0;
    for (int row = 0; row < grid; ++row) {
        for (int i = 0; i < samples; ++i) {
            shape_delta[i] = 0;
            if (mask)
                mask_delta[i] = 0;
        }
        int sx = x * 256 + step / 2, sy = y * 256 + row * step + step / 2;
        crossings(shape_delta, list->edges, split, sx, sy, step, samples);
        if (mask)
            crossings(mask_delta, list->edges + split, list->count - split, sx, sy, step, samples);
        int w = 0, mw = 0;
        for (int i = 0; i < samples; ++i) {
            w += shape_delta[i];
            if (mask)
                mw += mask_delta[i];
            if (inside(w, rule) && (!mask || inside(mw, mask->rule)))
                ++hits[i / grid];
        }
    }
    for (int i = 0; i < width; ++i)
        if (hits[i])
            shade(dst + 4 * i, color, style, x + i, y, style.antialias ? hits[i] : 16);
}

static ms_status check_view(const ms_path_view *view, const ms_surface *dst, size_t bytes,
                            ms_edge *work, size_t scratch)
{
    if (!view || (view->rule != MS_NONZERO && view->rule != MS_EVEN_ODD))
        return MS_INVALID;
    if (!valid_matrix(view->matrix))
        return MS_RANGE;
    const ms_path *p = view->path;
    ms_status status = check_path(p);
    if (status != MS_OK)
        return status;
    size_t commands = p->capacity * sizeof(ms_command);
    if (overlaps(work, scratch, view, sizeof *view) || overlaps(work, scratch, p, sizeof *p) ||
        overlaps(work, scratch, p->commands, commands) ||
        overlaps(dst->pixels, bytes, view, sizeof *view) ||
        overlaps(dst->pixels, bytes, p, sizeof *p) ||
        overlaps(dst->pixels, bytes, p->commands, commands))
        return MS_ALIAS;
    return MS_OK;
}

ms_status ms_fill_path(ms_surface *dst, const ms_path_view *shape, ms_style style, const ms_rect *clip,
                       const ms_path_view *mask, ms_edge *work, size_t capacity)
{
    size_t bytes;
    ms_status status = validate(dst, &bytes);
    if (status != MS_OK)
        return status;
    if (!work || style.width != 0 || !valid_op(style.op))
        return MS_INVALID;
    if (capacity > MS_MAX_EDGES)
        return MS_RANGE;
    size_t scratch = capacity * sizeof *work;
    if (scratch && scratch - 1 > UINTPTR_MAX - (uintptr_t)work)
        return MS_RANGE;
    if (overlaps(work, scratch, dst, sizeof *dst) || overlaps(work, scratch, dst->pixels, bytes) ||
        (clip && overlaps(work, scratch, clip, sizeof *clip)))
        return MS_ALIAS;
    status = ms_check_paint(style.paint, dst, bytes, work, scratch);
    if (status != MS_OK)
        return status;
    status = check_view(shape, dst, bytes, work, scratch);
    if (status != MS_OK)
        return status;
    if (mask) {
        status = check_view(mask, dst, bytes, work, scratch);
        if (status != MS_OK)
            return status;
    }
    edge_list list = {work, 0, capacity};
    status = build_edges(&list, shape);
    if (status != MS_OK)
        return status;
    size_t split = list.count;
    if (mask) {
        status = build_edges(&list, mask);
        if (status != MS_OK)
            return status;
        if (list.count == split)
            return MS_OK;
    }
    if (!split)
        return MS_OK;

    ms_rect area = {0, 0, dst->width, dst->height};
    if (clip)
        ms_clip(&area, area, *clip);
    ms_rect bounds = {MS_COORD_LIMIT, MS_COORD_LIMIT, -MS_COORD_LIMIT, -MS_COORD_LIMIT};
    for (size_t i = 0; i < split; ++i) {
        const ms_edge *e = &work[i];
        int x0 = e->x0 < e->x1 ? e->x0 : e->x1, x1 = e->x0 > e->x1 ? e->x0 : e->x1;
        int y0 = e->y0 < e->y1 ? e->y0 : e->y1, y1 = e->y0 > e->y1 ? e->y0 : e->y1;
        if (x0 / 256 < bounds.left)
            bounds.left = x0 / 256;
        if (y0 / 256 < bounds.top)
            bounds.top = y0 / 256;
        if ((x1 + 255) / 256 > bounds.right)
            bounds.right = (x1 + 255) / 256;
        if ((y1 + 255) / 256 > bounds.bottom)
            bounds.bottom = (y1 + 255) / 256;
    }
    ms_clip(&area, area, bounds);
    ms_pm32 color = ms_premultiply(style.color);
    for (int y = area.top; y < area.bottom; ++y)
        for (int x = area.left; x < area.right; x += TILE) {
            int width = area.right - x < TILE ? area.right - x : TILE;
            scan_tile(pixel(dst, x, y), x, y, width, &list, split, shape->rule, mask, color, style);
        }
    return MS_OK;
}
