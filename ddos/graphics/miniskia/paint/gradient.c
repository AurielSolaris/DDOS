/* SPDX-License-Identifier: Apache-2.0 AND BSD-3-Clause */
/* Adapted from SkLinearGradient.cpp, SkRadialGradient.cpp and SkRasterPipeline_opts.h.
 * Copyright 2012 Google Inc.
 * Copyright 2018 Google LLC
 * See UPSTREAM.md and LICENSES/Skia.txt.
 */
#include "internal.h"

ms_status ms_check_paint(const ms_paint *p, const ms_surface *dst, size_t bytes, const void *work,
                         size_t scratch)
{
    if (!p)
        return MS_OK;
    if (overlaps(p, sizeof *p, dst->pixels, bytes) ||
        (scratch && overlaps(p, sizeof *p, work, scratch)))
        return MS_ALIAS;
    if (p->kind == MS_SOLID)
        return MS_OK;
    if (p->kind != MS_LINEAR && p->kind != MS_RADIAL)
        return MS_INVALID;
    const ms_gradient *g = &p->gradient;
    if (!g->stops)
        return MS_INVALID;
    if (g->count < 2 || g->count > MS_MAX_STOPS)
        return MS_RANGE;
    size_t n = g->count * sizeof(ms_stop);
    if (n - 1 > UINTPTR_MAX - (uintptr_t)g->stops)
        return MS_RANGE;
    if (overlaps(g->stops, n, dst->pixels, bytes) || (scratch && overlaps(g->stops, n, work, scratch)))
        return MS_ALIAS;
    if (!valid_point(g->start))
        return MS_RANGE;
    if (p->kind == MS_LINEAR) {
        if (!valid_point(g->end) || (g->start.x == g->end.x && g->start.y == g->end.y))
            return MS_RANGE;
    } else if (!(g->radius > 0 && g->radius <= MS_COORD_LIMIT)) {
        return MS_RANGE;
    }
    float previous = 0;
    for (size_t i = 0; i < g->count; ++i) {
        float offset = g->stops[i].offset;
        if (!(offset >= previous && offset <= 1))
            return MS_INVALID;
        previous = offset;
    }
    return MS_OK;
}

/* Only needed inside the unit disk. Normalize before Newton iteration
 * to preserve precision close to a radial gradient's center. */
static double radius_fraction(double squared)
{
    if (squared >= 1)
        return 1;
    if (squared <= 0)
        return 0;
    double scale = 1;
    while (squared < 0.25) {
        squared *= 4;
        scale *= 0.5;
    }
    double r = 1;
    for (int i = 0; i < 6; ++i)
        r = 0.5 * (r + squared / r);
    return r * scale;
}

static ms_pm32 gradient(const ms_gradient *g, int radial, int x, int y)
{
    double u = x + 0.5 - g->start.x, v = y + 0.5 - g->start.y;
    double t;
    if (radial) {
        t = radius_fraction((u * u + v * v) / ((double)g->radius * g->radius));
    } else {
        double dx = (double)g->end.x - g->start.x, dy = (double)g->end.y - g->start.y;
        t = (u * dx + v * dy) / (dx * dx + dy * dy);
        if (t < 0)
            t = 0;
        if (t > 1)
            t = 1;
    }

    size_t i = 0;
    while (i < g->count && t >= g->stops[i].offset)
        ++i;
    if (!i)
        return ms_premultiply(g->stops[0].color);
    ms_pm32 a = ms_premultiply(g->stops[i - 1].color);
    if (i == g->count)
        return a;
    ms_pm32 b = ms_premultiply(g->stops[i].color);
    double t0 = g->stops[i - 1].offset;
    double f = (t - t0) / (g->stops[i].offset - t0);
    ms_pm32 result = 0;
    for (unsigned shift = 0; shift < 32; shift += 8) {
        int lo = (a >> shift) & 255u, hi = (b >> shift) & 255u;
        result |= (uint32_t)(lo + f * (hi - lo) + 0.5) << shift;
    }
    return result;
}

ms_pm32 ms_sample_paint(const ms_paint *paint, int x, int y)
{
    ms_pm32 color = paint->kind == MS_SOLID
                        ? ms_premultiply(paint->solid)
                        : gradient(&paint->gradient, paint->kind == MS_RADIAL, x, y);
    return ms_modulate(color, paint->opacity);
}
