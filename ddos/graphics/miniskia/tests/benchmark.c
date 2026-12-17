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
    ms_rect area = {0,0,WIDTH,HEIGHT};
    assert(ms_wrap(&src, pixels[0], sizeof pixels[0], WIDTH, HEIGHT, WIDTH*4) == MS_OK);
    assert(ms_wrap(&dst, pixels[1], sizeof pixels[1], WIDTH, HEIGHT, WIDTH*4) == MS_OK);
    assert(ms_clear(&src, 0x80442810) == MS_OK);
    ms_style style = {0x80442810, MS_SRC_OVER, 0, 1};
    const char *names[] = {"clear", "copy", "over", "ellipse AA (bounding box)"};
    for (int test = 0; test < 4; ++test) {
        unsigned iterations = test == 3 ? 100 : N;
        clock_t start = clock();
        for (unsigned i = 0; i < iterations; ++i) {
            ms_status result;
            if (test == 0)
                result = ms_clear(&dst, 0xff000000u + i);
            else if (test == 3)
                result = ms_draw_ellipse(&dst, area, style, NULL);
            else
                result = ms_blit(&dst, 0, 0, &src, area, test == 1 ? MS_SRC : MS_SRC_OVER);
            assert(result == MS_OK);
        }
        double seconds = (double)(clock() - start) / CLOCKS_PER_SEC;
        printf("%s %.2f CPU ns/pixel (host, %dx%d, %u iterations)\n",
               names[test], seconds * 1e9 / (WIDTH * HEIGHT * iterations), WIDTH, HEIGHT, iterations);
    }
}
