/* SPDX-License-Identifier: Apache-2.0 */
#include "miniskia.h"
#include <ddos.h>

static void *allocate(void *ctx, size_t bytes)
{
    (void)ctx;
    return malloc(bytes);
}

static void release(void *ctx, void *ptr)
{
    (void)ctx;
    free(ptr);
}

int main(void)
{
    ms_surface dst = {0};
    ms_style style = {0xffffffff, MS_SRC, 0, 1};
    ms_allocator allocator = {NULL, allocate, release};
    if (sqrtf(9) != 3 || floorf(-0.5f) != -1 || ceilf(0.5f) != 1 ||
        fabsf(sinf(1) - 0.841471f) > 0.000001f || fabsf(cosf(1) - 0.540302f) > 0.000001f)
        return 1;
    for (unsigned i = 0; i < 64; ++i) {
        if (ms_create(&dst, 128, 64, allocator) != MS_OK)
            return 2;
        int ok = ms_draw_circle(&dst, 4, 4, 2, style, NULL) == MS_OK &&
                 dst.pixels[2 * dst.stride + 2 * 4 + 3] == 96 &&
                 dst.pixels[4 * dst.stride + 4 * 4 + 3] == 255;
        ms_destroy(&dst);
        if (!ok)
            return 3;
    }
    return 0;
}
