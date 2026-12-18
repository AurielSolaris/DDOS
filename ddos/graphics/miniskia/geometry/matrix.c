/* SPDX-License-Identifier: Apache-2.0 AND BSD-3-Clause */
/* Affine subset of SkMatrix.cpp setConcat and setSinCos.
 * Copyright 2006 The Android Open Source Project
 * See UPSTREAM.md and LICENSES/Skia.txt.
 */
#include "internal.h"

ms_matrix ms_identity(void) { return (ms_matrix){1, 0, 0, 1, 0, 0}; }

ms_status ms_concat(ms_matrix *m, ms_matrix r)
{
    if (!m)
        return MS_INVALID;
    if (!valid_matrix(*m) || !valid_matrix(r))
        return MS_RANGE;
    ms_matrix result = {m->a * r.a + m->c * r.b,           m->b * r.a + m->d * r.b,
                        m->a * r.c + m->c * r.d,           m->b * r.c + m->d * r.d,
                        m->a * r.tx + m->c * r.ty + m->tx, m->b * r.tx + m->d * r.ty + m->ty};
    if (!valid_matrix(result))
        return MS_RANGE;
    *m = result;
    return MS_OK;
}

ms_status ms_translate(ms_matrix *m, float dx, float dy)
{
    return ms_concat(m, (ms_matrix){1, 0, 0, 1, dx, dy});
}

ms_status ms_scale(ms_matrix *m, float sx, float sy)
{
    return ms_concat(m, (ms_matrix){sx, 0, 0, sy, 0, 0});
}

ms_status ms_rotate(ms_matrix *m, float degrees)
{
    if (!(degrees >= -360000 && degrees <= 360000))
        return MS_RANGE;
    /* Reduce in degrees first for exact quarter turns. The residual is
     * at most pi/4. Evaluate both series without a libm dependency. */
    int turns = (int)(degrees / 90.0 + (degrees < 0 ? -0.5 : 0.5));
    double r = (degrees - turns * 90.0) * (3.14159265358979323846 / 180.0);
    double s = r, c = 1, st = r, ct = 1;
    for (int k = 2; k <= 12; k += 2) {
        st *= -r * r / (k * (k + 1));
        ct *= -r * r / (k * (k - 1));
        s += st;
        c += ct;
    }
    if ((unsigned)turns & 1) {
        double old = c;
        c = -s;
        s = old;
    }
    if ((unsigned)turns & 2) {
        s = -s;
        c = -c;
    }
    return ms_concat(m, (ms_matrix){c, s, -s, c, 0, 0});
}

ms_status ms_map_point(ms_point *out, ms_matrix m, ms_point p)
{
    if (!out)
        return MS_INVALID;
    if (!valid_matrix(m) || !valid_point(p))
        return MS_RANGE;
    ms_point q = {m.a * p.x + m.c * p.y + m.tx, m.b * p.x + m.d * p.y + m.ty};
    if (!valid_point(q))
        return MS_RANGE;
    *out = q;
    return MS_OK;
}
