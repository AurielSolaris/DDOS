/* SPDX-License-Identifier: Apache-2.0 AND BSD-3-Clause */
/* Adapted from SkBlendMode.cpp and SkRasterPipeline_opts.h.
 * Copyright 2017 Google LLC
 * Copyright 2018 Google LLC
 * See UPSTREAM.md and LICENSES/Skia.txt.
 */
#include "internal.h"

ms_pm32 ms_modulate(ms_pm32 src, uint8_t opacity)
{
    if (opacity == 255)
        return src;
    ms_pm32 result = 0;
    for (unsigned shift = 0; shift < 32; shift += 8) {
        unsigned c = (src >> shift) & 255u;
        result |= ((c * opacity + 127) / 255) << shift;
    }
    return result;
}

/* Coverage interpolates the complete Porter-Duff result against the
 * original pixel. Source opacity has already been applied to all lanes. */
void ms_composite(unsigned char *dst, ms_pm32 src, ms_op op, unsigned hits)
{
    unsigned sa = src >> 24;
    unsigned da = (op == MS_SRC || op == MS_CLEAR) ? 0 : dst[3];
    unsigned fs = 0, fd = 0;
    switch (op) {
    case MS_DST:
        return;
    case MS_CLEAR:
        break;
    case MS_SRC:
        fs = 255;
        break;
    case MS_SRC_IN:
        fs = da;
        break;
    case MS_DST_IN:
        fd = sa;
        break;
    case MS_SRC_OUT:
        fs = 255 - da;
        break;
    case MS_DST_OUT:
        fd = 255 - sa;
        break;
    case MS_SRC_ATOP:
        fs = da;
        fd = 255 - sa;
        break;
    case MS_DST_ATOP:
        fs = 255 - da;
        fd = sa;
        break;
    case MS_XOR:
        fs = 255 - da;
        fd = 255 - sa;
        break;
    case MS_SRC_OVER:
    case MS_DST_OVER:
        break;
    }
    for (unsigned i = 0; i < 4; ++i) {
        unsigned s = (src >> (8 * i)) & 255u;
        unsigned value;
        if (op == MS_SRC_OVER)
            value = over_channel(s, dst[i], 256 - sa);
        else if (op == MS_DST_OVER)
            value = over_channel(dst[i], s, 256 - da);
        else
            value = (s * fs + (fd ? dst[i] * fd : 0) + 127) / 255;
        dst[i] = hits == 16 ? value : (value * hits + dst[i] * (16 - hits) + 8) >> 4;
    }
}
