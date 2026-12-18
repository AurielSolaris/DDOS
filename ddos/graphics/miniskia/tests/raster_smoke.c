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

static int check_paths(ms_surface *dst)
{
    ms_command commands[4], clips[4];
    ms_path p = {commands, 4, 0}, q = {clips, 4, 0};
    ms_edge edges[128];
    ms_path_view shape = {&p, ms_identity(), MS_NONZERO};
    ms_path_view mask = {&q, ms_identity(), MS_EVEN_ODD};
    ms_style fill = {0xffffffff, MS_SRC, 0, 1, NULL};
    if (ms_move_to(&p, 0, 8) || ms_cubic_to(&p, 0, 0, 8, 0, 8, 8) || ms_quad_to(&p, 4, 12, 0, 8) ||
        ms_close(&p) || ms_translate(&shape.matrix, 24, 0) || ms_rotate(&shape.matrix, 90) ||
        ms_move_to(&q, 16, 0) || ms_line_to(&q, 20, 0) || ms_line_to(&q, 20, 8) ||
        ms_line_to(&q, 16, 8))
        return 0;
    if (ms_fill_path(dst, &shape, fill, NULL, &mask, edges, 128) != MS_OK)
        return 0;
    unsigned char *row = dst->pixels + 4 * dst->stride;
    return row[18 * 4 + 3] == 255 && row[20 * 4 + 3] == 0 && row[15 * 4 + 3] == 0;
}

static int check_paint(ms_surface *dst)
{
    const ms_stop stops[] = {{0, 0xffff0000}, {1, 0xff0000ff}};
    ms_paint paint = {
        .kind = MS_LINEAR, .opacity = 255, .gradient = {{0.5f, 0.5f}, {2.5f, 0.5f}, 2, stops, 2}};
    ms_style fill = {.paint = &paint, .op = MS_SRC};
    ms_rect target = {0, 0, 3, 1};
    if (ms_draw_rect(dst, target, fill, NULL) != MS_OK || dst->pixels[4] != 128 ||
        dst->pixels[6] != 128)
        return 0;
    paint.kind = MS_RADIAL;
    paint.opacity = 128;
    fill.op = MS_SRC_IN;
    if (ms_draw_rect(dst, target, fill, NULL) != MS_OK || dst->pixels[4] != 64 ||
        dst->pixels[6] != 64 || dst->pixels[7] != 128)
        return 0;
    unsigned char bytes[] = {0, 0, 255, 255, 255, 0, 0, 255};
    ms_surface src = {0};
    ms_rect crop = {0, 0, 2, 1};
    if (ms_wrap(&src, bytes, sizeof bytes, 2, 1, 8) != MS_OK)
        return 0;
    int ok = ms_draw_image(dst, target, &src, crop, MS_NEAREST, 255, MS_SRC, NULL) == MS_OK &&
             dst->pixels[6] == 255 && dst->pixels[4] == 0 &&
             ms_draw_image(dst, target, &src, crop, MS_BILINEAR, 255, MS_SRC, NULL) == MS_OK &&
             dst->pixels[6] == 128 && dst->pixels[4] == 128;
    ms_destroy(&src);
    return ok;
}

int main(void)
{
    ms_surface dst = {0};
    ms_style style = {0xffffffff, MS_SRC, 0, 1, NULL};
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
        int paths_ok = i || check_paths(&dst);
        int paint_ok = i || check_paint(&dst);
        ms_destroy(&dst);
        if (!paint_ok)
            return 5;
        if (!paths_ok)
            return 4;
        if (!ok)
            return 3;
    }
    return 0;
}
