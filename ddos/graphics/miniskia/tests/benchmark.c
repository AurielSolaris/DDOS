/* SPDX-License-Identifier: Apache-2.0 */
#include "miniskia.h"
#include <assert.h>
#include <stdio.h>
#include <time.h>

enum { WIDTH = 128, HEIGHT = 64, N = 4000 };
static unsigned char pixels[2][WIDTH * HEIGHT * 4];

int main(void)
{
    ms_surface src = {0}, dst = {0};
    ms_rect area = {0, 0, WIDTH, HEIGHT};
    assert(ms_wrap(&src, pixels[0], sizeof pixels[0], WIDTH, HEIGHT, WIDTH * 4) == MS_OK);
    assert(ms_wrap(&dst, pixels[1], sizeof pixels[1], WIDTH, HEIGHT, WIDTH * 4) == MS_OK);
    assert(ms_clear(&src, 0x80442810) == MS_OK);
    ms_style style = {0x80442810, MS_SRC_OVER, 0, 1, NULL};
    ms_command commands[4];
    ms_path p = {commands, 4, 0};
    ms_edge edges[256];
    ms_path_view shape = {&p, ms_identity(), MS_NONZERO};
    assert(ms_move_to(&p, 0, 32) == MS_OK);
    assert(ms_cubic_to(&p, 0, -8, 128, -8, 128, 32) == MS_OK);
    assert(ms_quad_to(&p, 64, 96, 0, 32) == MS_OK);
    const ms_stop stops[] = {{0, 0x00ff0000}, {1, 0xff0000ff}};
    ms_paint gradient = {
        .kind = MS_LINEAR, .opacity = 200, .gradient = {{0, 0}, {WIDTH, HEIGHT}, 0, stops, 2}};
    ms_style fill = {.op = MS_SRC_OVER, .paint = &gradient};
    const char *names[] = {"clear",          "copy",   "over",    "ellipse AA (bounding box)",
                           "path AA (tile)", "linear", "bilinear"};
    for (int test = 0; test < 7; ++test) {
        unsigned iterations = test >= 3 ? 100 : N;
        clock_t start = clock();
        for (unsigned i = 0; i < iterations; ++i) {
            ms_status result;
            if (test == 0)
                result = ms_clear(&dst, 0xff000000u + i);
            else if (test == 6)
                result = ms_draw_image(&dst, area, &src, (ms_rect){0, 0, 64, 32}, MS_BILINEAR, 128,
                                       MS_SRC_OVER, NULL);
            else if (test == 5)
                result = ms_draw_rect(&dst, area, fill, NULL);
            else if (test == 4)
                result = ms_fill_path(&dst, &shape, style, NULL, NULL, edges, 256);
            else if (test == 3)
                result = ms_draw_ellipse(&dst, area, style, NULL);
            else
                result = ms_blit(&dst, 0, 0, &src, area, test == 1 ? MS_SRC : MS_SRC_OVER);
            assert(result == MS_OK);
        }
        double seconds = (double)(clock() - start) / CLOCKS_PER_SEC;
        printf("%s %.2f CPU ns/pixel (host, %dx%d, %u iterations)\n", names[test],
               seconds * 1e9 / (WIDTH * HEIGHT * iterations), WIDTH, HEIGHT, iterations);
    }
}
