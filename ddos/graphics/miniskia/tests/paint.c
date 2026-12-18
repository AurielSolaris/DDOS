/* SPDX-License-Identifier: Apache-2.0 */
#include "miniskia.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

enum { W = 9, H = 5, PITCH = 39 };
static _Alignas(ms_stop) unsigned char bytes[PITCH * H + 2];
static ms_surface dst;
static const ms_rect all = {0, 0, W, H};

static ms_pm32 read_pixel(int x, int y)
{
    const unsigned char *p = bytes + 1 + y * PITCH + 4 * x;
    return p[0] | (unsigned)p[1] << 8 | (unsigned)p[2] << 16 | (unsigned)p[3] << 24;
}

/* Independent normalized Porter-Duff reference, except the pinned legacy over rule. */
static unsigned reference(ms_op op, unsigned s, unsigned d, unsigned sa, unsigned da)
{
    double a = sa / 255.0, b = da / 255.0, v = 0;
    switch (op) {
    case MS_CLEAR:
        return 0;
    case MS_SRC:
        return s;
    case MS_DST:
        return d;
    case MS_SRC_OVER:
        return s + d * (256 - sa) / 256;
    case MS_DST_OVER:
        return d + s * (256 - da) / 256;
    case MS_SRC_IN:
        v = s * b;
        break;
    case MS_DST_IN:
        v = d * a;
        break;
    case MS_SRC_OUT:
        v = s * (1 - b);
        break;
    case MS_DST_OUT:
        v = d * (1 - a);
        break;
    case MS_SRC_ATOP:
        v = s * b + d * (1 - a);
        break;
    case MS_DST_ATOP:
        v = d * a + s * (1 - b);
        break;
    case MS_XOR:
        v = s * (1 - b) + d * (1 - a);
        break;
    }
    return (unsigned)(v + 0.5);
}

static void operators(void)
{
    unsigned char s[4];
    ms_surface src = {0};
    assert(ms_wrap(&src, s, 4, 1, 1, 4) == MS_OK);
    for (int op = MS_SRC; op <= MS_XOR; ++op)
        for (unsigned sa = 0; sa <= 255; ++sa)
            for (unsigned da = 0; da <= 255; ++da) {
                s[0] = sa;
                s[1] = sa / 3;
                s[2] = 0;
                s[3] = sa;
                unsigned char d[4] = {0, da / 2, da, da};
                memcpy(dst.pixels, d, 4);
                assert(ms_blit(&dst, 0, 0, &src, (ms_rect){0, 0, 1, 1}, (ms_op)op) == MS_OK);
                for (int i = 0; i < 4; ++i) {
                    assert(dst.pixels[i] == reference((ms_op)op, s[i], d[i], sa, da));
                    assert(dst.pixels[i] <= dst.pixels[3]);
                }
            }
    ms_destroy(&src);
}

static void gradients(void)
{
    ms_stop stops[] = {{0, 0x00ff0000}, {0.5f, 0xff0000ff}, {1, 0xff00ff00}};
    ms_paint paint = {
        .kind = MS_LINEAR, .opacity = 255, .gradient = {{0.5f, 0.5f}, {8.5f, 0.5f}, 0, stops, 3}};
    ms_style style = {.op = MS_SRC, .paint = &paint};
    assert(ms_draw_rect(&dst, all, style, NULL) == MS_OK);
    assert(read_pixel(0, 0) == 0 && read_pixel(2, 1) == 0x80000080);
    assert(read_pixel(4, 0) == 0xff0000ff && read_pixel(6, 3) == 0xff008080);
    assert(read_pixel(8, 4) == 0xff00ff00);
    paint.kind = MS_RADIAL;
    paint.gradient.start = (ms_point){4.5f, 2.5f};
    paint.gradient.radius = 4;
    assert(ms_draw_rect(&dst, all, style, NULL) == MS_OK);
    assert(read_pixel(4, 2) == 0 && read_pixel(3, 2) == 0x80000080);
    assert(read_pixel(4, 0) == 0xff0000ff && read_pixel(8, 4) == 0xff00ff00);
    assert(read_pixel(5, 3) == 0xb40000b4);
    paint.opacity = 128;
    assert(ms_draw_circle(&dst, 4, 2, 2, style, NULL) == MS_OK);
    assert(read_pixel(3, 2) == 0x40000040);
    paint.kind = MS_SOLID;
    paint.solid = 0x80ff0000;
    assert(ms_draw_rect(&dst, all, style, NULL) == MS_OK);
    assert(read_pixel(3, 2) == 0x40400000);
    style.op = MS_SRC_OVER;
    paint.opacity = 0;
    assert(ms_draw_rect(&dst, all, style, NULL) == MS_OK && read_pixel(0, 0) == 0x40400000);
    style.op = MS_SRC;
    assert(ms_draw_rect(&dst, all, style, NULL) == MS_OK && read_pixel(0, 0) == 0);
}

static void paths(void)
{
    ms_stop stops[] = {{0, 0xff000000}, {0.5f, 0xffff0000}, {0.5f, 0xff00ff00}, {1, 0xffffffff}};
    ms_paint paint = {
        .kind = MS_LINEAR, .opacity = 255, .gradient = {{0.5f, 0.5f}, {8.5f, 0.5f}, 0, stops, 4}};
    ms_style style = {.op = MS_SRC, .antialias = 1, .paint = &paint};
    ms_command commands[4];
    ms_path p = {commands, 4, 0};
    ms_path_view shape = {&p, ms_identity(), MS_NONZERO};
    ms_edge work[8];
    assert(ms_move_to(&p, 0, 0) == MS_OK && ms_line_to(&p, 9, 0) == MS_OK &&
           ms_line_to(&p, 9, 5) == MS_OK && ms_line_to(&p, 0, 5) == MS_OK);
    assert(ms_fill_path(&dst, &shape, style, NULL, NULL, work, 8) == MS_OK);
    assert(read_pixel(4, 2) == 0xff00ff00 && read_pixel(2, 4) == 0xff800000);
    unsigned char copy[sizeof bytes];
    memcpy(copy, bytes, sizeof bytes);
    paint.gradient.stops = (ms_stop *)work;
    assert(ms_fill_path(&dst, &shape, style, NULL, NULL, work, 8) == MS_ALIAS);
    paint.gradient.stops = stops;
    stops[2].offset = 0.1f;
    assert(ms_draw_rect(&dst, all, style, NULL) == MS_INVALID);
    stops[2].offset = NAN;
    assert(ms_draw_rect(&dst, all, style, NULL) == MS_INVALID);
    stops[2].offset = 0.5f;
    paint.gradient.end = paint.gradient.start;
    assert(ms_draw_rect(&dst, all, style, NULL) == MS_RANGE);
    paint.kind = MS_RADIAL;
    paint.gradient.radius = -1;
    assert(ms_draw_rect(&dst, all, style, NULL) == MS_RANGE);
    paint.gradient.radius = 4;
    paint.gradient.count = SIZE_MAX;
    assert(ms_draw_rect(&dst, all, style, NULL) == MS_RANGE);
    assert(!memcmp(copy, bytes, sizeof bytes));
}

/* Compare all output sizes against independent rational center coordinates.
 * Use a black-to-white 2x2 diagonal ramp with a transparent corner. */
static void resize_grid(void)
{
    unsigned char data[16] = {0, 0, 0, 255, 255, 255, 255, 255, 255, 255, 255, 255, 0, 0, 0, 0};
    ms_surface src = {0};
    assert(ms_wrap(&src, data, 16, 2, 2, 8) == MS_OK);
    for (int w = 1; w <= W; ++w)
        for (int h = 1; h <= H; ++h) {
            assert(ms_draw_image(&dst, (ms_rect){0, 0, w, h}, &src, (ms_rect){0, 0, 2, 2}, MS_BILINEAR,
                                 255, MS_SRC, NULL) == MS_OK);
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x) {
                    int u = 4 * x + 2 - w, v = 4 * y + 2 - h;
                    u = u < 0 ? 0 : u > 2 * w ? 2 * w : u;
                    v = v < 0 ? 0 : v > 2 * h ? 2 * h : v;
                    int den = 4 * w * h;
                    unsigned a = (255 * (den - u * v) + den / 2) / den;
                    unsigned c = (255 * (u * (2 * h - v) + v * (2 * w - u)) + den / 2) / den;
                    assert(read_pixel(x, y) == ((a << 24) | c * 0x010101u));
                }
        }
    ms_destroy(&src);
}

static void images(void)
{
    unsigned char data[] = {99, 0, 0, 255, 255, 0, 255, 0, 255, 77, 66, 255, 0, 0, 255, 0, 0, 0, 0};
    ms_surface src = {0};
    assert(ms_wrap(&src, data + 1, 18, 2, 2, 10) == MS_OK);
    ms_rect crop = {0, 0, 2, 2}, bounds = {0, 0, 3, 3};
    assert(ms_draw_image(&dst, bounds, &src, crop, MS_NEAREST, 255, MS_SRC, NULL) == MS_OK);
    assert(read_pixel(1, 1) == 0xffff0000 && read_pixel(2, 0) == 0xff00ff00);
    assert(read_pixel(0, 2) == 0xff0000ff && read_pixel(2, 2) == 0);
    assert(ms_draw_image(&dst, bounds, &src, crop, MS_BILINEAR, 255, MS_SRC, NULL) == MS_OK);
    assert(read_pixel(1, 1) == 0xbf404040 && read_pixel(1, 0) == 0xff808000);
    assert(read_pixel(0, 0) == 0xffff0000 && read_pixel(2, 2) == 0);
    assert(ms_clear(&dst, 0) == MS_OK);
    ms_rect clip = {0, 0, 1, 1};
    assert(ms_draw_image(&dst, (ms_rect){-1, -1, 2, 2}, &src, crop, MS_BILINEAR, 128, MS_SRC, &clip) ==
           MS_OK);
    assert(read_pixel(0, 0) == 0x60202020 && !read_pixel(1, 0));
    assert(ms_draw_image(&dst, all, &src, (ms_rect){1, 0, 2, 1}, MS_BILINEAR, 255, MS_SRC, NULL) ==
           MS_OK);
    assert(read_pixel(0, 0) == 0xff00ff00 && read_pixel(8, 4) == 0xff00ff00);
    unsigned char copy[sizeof bytes];
    memcpy(copy, bytes, sizeof bytes);
    assert(ms_draw_image(&dst, all, &dst, crop, MS_BILINEAR, 255, MS_SRC, NULL) == MS_ALIAS);
    assert(ms_draw_image(&dst, all, &src, all, MS_NEAREST, 255, MS_SRC, NULL) == MS_RANGE);
    assert(ms_draw_image(&dst, all, &src, crop, 99, 255, MS_SRC, NULL) == MS_INVALID);
    assert(ms_draw_image(&dst, (ms_rect){INT32_MIN, 0, INT32_MAX, 3}, &src, crop, MS_NEAREST, 255,
                         MS_SRC, NULL) == MS_RANGE);
    src.capacity--;
    assert(ms_draw_image(&dst, all, &src, crop, MS_NEAREST, 255, MS_SRC, NULL) == MS_RANGE);
    assert(!memcmp(copy, bytes, sizeof bytes));
    ms_destroy(&src);
}

int main(void)
{
    memset(bytes, 0xa5, sizeof bytes);
    assert(ms_wrap(&dst, bytes + 1, PITCH * (H - 1) + 4 * W, W, H, PITCH) == MS_OK);
    operators();
    gradients();
    paths();
    images();
    resize_grid();
    for (int y = 0; y < H; ++y)
        for (int i = W * 4; i < PITCH; ++i)
            assert(bytes[1 + y * PITCH + i] == 0xa5);
    assert(bytes[0] == 0xa5 && bytes[sizeof bytes - 1] == 0xa5);
    ms_destroy(&dst);
    puts("MiniSkia paint passed");
}
