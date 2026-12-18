/* SPDX-License-Identifier: Apache-2.0 */
#include "miniskia.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

enum { N = 8, PITCH = 35 };
static unsigned char storage[2 + PITCH * N];
static ms_surface dst;
static const ms_style white = {0xffffffff, MS_SRC, 0, 0, NULL};

static unsigned alpha(int x, int y) { return dst.pixels[y * PITCH + x * 4 + 3]; }

static void reset(void) { assert(ms_clear(&dst, 0) == MS_OK); }

static void mask(const char *pattern)
{
    for (int y = 0; y < N; ++y)
        for (int x = 0; x < N; ++x)
            assert(alpha(x, y) == (pattern[y * N + x] == '#' ? 255u : 0u));
    reset();
}

static void shapes(void)
{
    ms_rect box = {1, 1, 7, 7};
    ms_rect clip = {-3, 2, 4, 6};
    assert(ms_draw_rect(&dst, (ms_rect){INT32_MIN, 3, INT32_MAX, 7}, white, &clip) == MS_OK);
    mask("........"
         "........"
         "........"
         "####...."
         "####...."
         "####...."
         "........"
         "........");
    assert(ms_draw_circle(&dst, 4, 4, 3, white, NULL) == MS_OK);
    mask("........"
         "..####.."
         ".######."
         ".######."
         ".######."
         ".######."
         "..####.."
         "........");
    assert(ms_draw_ellipse(&dst, (ms_rect){1, 2, 7, 6}, white, NULL) == MS_OK);
    mask("........"
         "........"
         "..####.."
         ".######."
         ".######."
         "..####.."
         "........"
         "........");
    assert(ms_draw_round_rect(&dst, box, 2, white, NULL) == MS_OK);
    mask("........"
         "..####.."
         ".######."
         ".######."
         ".######."
         ".######."
         "..####.."
         "........");
    ms_style stroke = white;
    stroke.width = 2;
    assert(ms_draw_rect(&dst, box, stroke, NULL) == MS_OK);
    mask("########"
         "########"
         "##....##"
         "##....##"
         "##....##"
         "##....##"
         "########"
         "########");
    assert(ms_draw_circle(&dst, 4, 4, 2, stroke, NULL) == MS_OK);
    mask("........"
         "..####.."
         ".######."
         ".##..##."
         ".##..##."
         ".######."
         "..####.."
         "........");
    stroke.width = 1;
    assert(ms_draw_line(&dst, -1, -1, 9, 9, stroke, &clip) == MS_OK);
    mask("........"
         "........"
         "..#....."
         "...#...."
         "........"
         "........"
         "........"
         "........");
    assert(ms_draw_line(&dst, 2, 3, 2, 3, stroke, NULL) == MS_OK);
    assert(alpha(2, 3) == 255 && !alpha(1, 3));
    reset();
}

static void coverage(void)
{
    ms_style aa = white;
    aa.antialias = 1;
    assert(ms_draw_circle(&dst, 4, 4, 2, aa, NULL) == MS_OK);
    assert(alpha(2, 2) == 96 && alpha(3, 3) == 255);
    for (int y = 0; y < N; ++y)
        for (int x = 0; x < N; ++x)
            assert(alpha(x, y) == alpha(7 - y, x));
    unsigned char copy[sizeof storage];
    memcpy(copy, storage, sizeof copy);
    reset();
    assert(ms_draw_round_rect(&dst, (ms_rect){2, 2, 6, 6}, INT32_MAX, aa, NULL) == MS_OK);
    assert(memcmp(copy, storage, sizeof copy) == 0);
    reset();
    aa.width = 1;
    aa.color = 0x80ff0000;
    aa.op = MS_SRC_OVER;
    assert(ms_draw_line(&dst, 0, 1, 6, 5, aa, NULL) == MS_OK);
    memcpy(copy, storage, sizeof copy);
    reset();
    for (int x = 0; x < N; ++x) {
        ms_rect strip = {x, 0, x + 1, N};
        assert(ms_draw_line(&dst, 6, 5, 0, 1, aa, &strip) == MS_OK);
    }
    assert(memcmp(copy, storage, sizeof copy) == 0);
    assert(alpha(3, 3) > 0 && alpha(3, 3) <= 128);
    assert(ms_clear(&dst, 0xff0000ff) == MS_OK);
    aa.width = 0;
    assert(ms_draw_circle(&dst, 4, 4, 2, aa, NULL) == MS_OK);
    assert(memcmp(dst.pixels + 2 * PITCH + 8, (unsigned char[]){207, 0, 48, 255}, 4) == 0);
    aa.op = MS_SRC;
    aa.color = 0;
    assert(ms_draw_circle(&dst, 4, 4, 2, aa, NULL) == MS_OK);
    assert(alpha(2, 2) == 159 && !alpha(3, 3));
    reset();
}

static void boundaries(void)
{
    ms_style style = {0x80204060, MS_SRC_OVER, 0, 1, NULL};
    assert(ms_draw_rect(&dst, (ms_rect){0, 0, 3, N}, style, NULL) == MS_OK);
    assert(ms_draw_rect(&dst, (ms_rect){3, 0, N, N}, style, NULL) == MS_OK);
    for (int y = 0; y < N; ++y)
        for (int x = 0; x < N; ++x)
            assert(alpha(x, y) == 128);
    reset();

    style = white;
    style.width = 2;
    assert(ms_draw_line(&dst, -3, 4, 11, 4, style, NULL) == MS_OK);
    mask("........"
         "........"
         "........"
         "########"
         "########"
         "........"
         "........"
         "........");
    assert(ms_draw_ellipse(&dst, (ms_rect){1, 2, 7, 6}, style, NULL) == MS_OK);
    mask("........"
         "..####.."
         ".######."
         "##....##"
         "##....##"
         ".######."
         "..####.."
         "........");
    assert(ms_draw_round_rect(&dst, (ms_rect){1, 1, 7, 7}, 2, style, NULL) == MS_OK);
    /* Outer corner at (3,3). The sample (1.5,0.5) has distance squared 8.5 < 9. */
    mask(".######."
         "########"
         "##....##"
         "##....##"
         "##....##"
         "##....##"
         "########"
         ".######.");

    style.antialias = 1;
    style.width = MS_MAX_STROKE;
    assert(ms_draw_circle(&dst, 4096, 4096, 4096, style, NULL) == MS_OK);
    assert(!alpha(0, 0));
    assert(ms_draw_line(&dst, -4096, -4096, 4096, 4096, style, NULL) == MS_OK);
    assert(alpha(7, 7) == 255);
    reset();
    assert(ms_draw_line(&dst, 0, -8192, 8192, 0, style, NULL) == MS_OK);
    assert(!alpha(0, 0));
    assert(ms_draw_circle(&dst, 0, 0, 4097, style, NULL) == MS_RANGE);
    assert(ms_draw_ellipse(&dst, (ms_rect){INT32_MIN, 0, INT32_MAX, 8}, style, NULL) == MS_RANGE);
    assert(ms_draw_rect(&dst, (ms_rect){INT32_MIN, INT32_MIN, INT32_MAX, INT32_MAX}, style, NULL) ==
           MS_OK);
    assert(!alpha(4, 4));
}

static void invalid(void)
{
    ms_rect r = {0, 0, N, N}, empty = {5, 5, 1, 1};
    unsigned char before[sizeof storage];
    memcpy(before, storage, sizeof storage);
    assert(ms_draw_rect(NULL, r, white, NULL) == MS_INVALID);
    assert(ms_draw_rect(&dst, r, white, &empty) == MS_OK);
    assert(ms_draw_ellipse(&dst, empty, white, NULL) == MS_OK);
    assert(ms_draw_circle(&dst, 4, 4, -1, white, NULL) == MS_RANGE);
    assert(ms_draw_circle(&dst, INT32_MAX, INT32_MIN, 1, white, NULL) == MS_OK);
    assert(ms_draw_round_rect(&dst, r, -1, white, NULL) == MS_RANGE);
    assert(ms_draw_line(&dst, 1, 2, 3, 4, white, NULL) == MS_RANGE);
    ms_style bad = white;
    bad.width = INT32_MAX;
    assert(ms_draw_rect(&dst, r, bad, NULL) == MS_RANGE);
    bad.width = 1;
    assert(ms_draw_line(&dst, INT32_MIN, 0, INT32_MAX, 1, bad, NULL) == MS_RANGE);
    bad.op = (ms_op)42;
    assert(ms_draw_ellipse(&dst, r, bad, NULL) == MS_INVALID);
    dst.capacity--;
    assert(ms_draw_rect(&dst, r, white, NULL) == MS_RANGE);
    dst.capacity++;
    assert(memcmp(before, storage, sizeof storage) == 0);
}

int main(void)
{
    memset(storage, 0xa5, sizeof storage);
    assert(ms_wrap(&dst, storage + 1, PITCH * (N - 1) + N * 4, N, N, PITCH) == MS_OK);
    reset();
    shapes();
    coverage();
    boundaries();
    invalid();
    assert(storage[0] == 0xa5 && storage[sizeof storage - 1] == 0xa5);
    for (int y = 0; y < N; ++y)
        for (int i = 4 * N; i < PITCH; ++i)
            assert(dst.pixels[y * PITCH + i] == 0xa5);
    ms_destroy(&dst);
    puts("MiniSkia raster passed");
}
