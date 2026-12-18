/* SPDX-License-Identifier: Apache-2.0 */
#include "miniskia.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

enum { W = 72, H = 12, STRIDE = W * 4 + 3 };
static _Alignas(ms_edge) unsigned char pixels[STRIDE * H + 2], before[sizeof pixels];
static ms_surface dst;
static ms_command commands[40], clips[12];
static ms_path path = {commands, 40, 0}, clip = {clips, 12, 0};
static ms_edge edges[256];
static ms_style white = {0xffffffff, MS_SRC, 0, 0, NULL};

static unsigned alpha(int x, int y) { return pixels[1 + y * STRIDE + x * 4 + 3]; }

static ms_path_view view(ms_path *p) { return (ms_path_view){p, ms_identity(), MS_NONZERO}; }

static void reset(void)
{
    assert(ms_clear(&dst, 0) == MS_OK);
    path.count = clip.count = 0;
}

static void rect(ms_path *p, int x, int y, int w, int h)
{
    assert(ms_move_to(p, x, y) == MS_OK);
    assert(ms_line_to(p, x + w, y) == MS_OK);
    assert(ms_line_to(p, x + w, y + h) == MS_OK);
    assert(ms_line_to(p, x, y + h) == MS_OK);
    assert(ms_close(p) == MS_OK);
}

static void fill(ms_path_view shape, const ms_path_view *mask, ms_style style)
{
    assert(ms_fill_path(&dst, &shape, style, NULL, mask, edges, 256) == MS_OK);
}

static void winding(void)
{
    reset();
    rect(&path, -4, 1, 78, 10);
    rect(&path, 2, 2, 67, 8);
    ms_path_view shape = view(&path);
    fill(shape, NULL, white);
    assert(alpha(33, 4) == 255 && alpha(71, 1) == 255 && !alpha(0, 0));
    assert(ms_clear(&dst, 0) == MS_OK);
    shape.rule = MS_EVEN_ODD;
    fill(shape, NULL, white);
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
            assert(alpha(x, y) ==
                   ((y >= 1 && y < 11 && (x < 2 || x >= 69 || y < 2 || y >= 10)) ? 255u : 0u));
    memcpy(before, pixels, sizeof pixels);
    reset();
    rect(&path, -4, 1, 78, 10);
    rect(&path, 69, 2, -67, 8);
    fill(view(&path), NULL, white);
    assert(!memcmp(before, pixels, sizeof pixels));
}

static void transforms(void)
{
    reset();
    ms_matrix m = ms_identity();
    assert(ms_translate(&m, 10, 2) == MS_OK);
    assert(ms_rotate(&m, 90) == MS_OK);
    assert(ms_scale(&m, 2, 3) == MS_OK);
    ms_point out;
    assert(ms_map_point(&out, m, (ms_point){1, 2}) == MS_OK && out.x == 4 && out.y == 4);
    rect(&path, 0, 0, 2, 1);
    ms_path_view shape = {&path, m, MS_NONZERO};
    fill(shape, NULL, white);
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
            assert(alpha(x, y) == ((x >= 7 && x < 10 && y >= 2 && y < 6) ? 255u : 0u));
    m = ms_identity();
    assert(ms_rotate(&m, -315) == MS_OK);
    assert(ms_map_point(&out, m, (ms_point){1, 0}) == MS_OK);
    assert(out.x > 0.70710f && out.x < 0.70711f && out.y > 0.70710f && out.y < 0.70711f);
    for (int quarter = -4; quarter <= 4; ++quarter) {
        m = ms_identity();
        assert(ms_rotate(&m, (float)(quarter * 90)) == MS_OK);
        assert(ms_rotate(&m, (float)(-quarter * 90)) == MS_OK);
        assert(ms_map_point(&out, m, (ms_point){3, -7}) == MS_OK);
        assert(out.x == 3 && out.y == -7);
    }
    ms_matrix saved = m;
    assert(ms_rotate(&m, NAN) == MS_RANGE);
    assert(ms_scale(&m, INFINITY, 1) == MS_RANGE);
    assert(!memcmp(&saved, &m, sizeof m));
}

static void curves(void)
{
    reset();
    assert(ms_move_to(&path, 0, 8) == MS_OK);
    assert(ms_quad_to(&path, 4, 0, 8, 8) == MS_OK);
    fill(view(&path), NULL, white);
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < 8; ++x) {
            double u = x + 0.5 - 4;
            assert(alpha(x, y) == ((y < 8 && y + 0.5 >= 4 + u * u / 4) ? 255u : 0u));
        }
    reset();
    assert(ms_move_to(&path, 0, 8) == MS_OK);
    assert(ms_cubic_to(&path, 0, 0, 8, 0, 8, 8) == MS_OK);
    assert(ms_close(&path) == MS_OK);
    fill(view(&path), NULL, white);
    assert(alpha(3, 2) == 255 && !alpha(3, 1) && !alpha(0, 2) && !alpha(4, 8));
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < 8; ++x)
            assert(alpha(x, y) == alpha(7 - x, y));
    memcpy(before, pixels, sizeof pixels);
    reset();
    assert(ms_move_to(&path, 8, 8) == MS_OK);
    assert(ms_cubic_to(&path, 8, 0, 0, 0, 0, 8) == MS_OK);
    fill(view(&path), NULL, white);
    assert(!memcmp(before, pixels, sizeof pixels));
}

static void clipping(void)
{
    reset();
    assert(ms_move_to(&path, 0, 0) == MS_OK);
    assert(ms_line_to(&path, 8, 0) == MS_OK);
    assert(ms_line_to(&path, 0, 8) == MS_OK);
    ms_style aa = {0xffffffff, MS_SRC_OVER, 0, 1, NULL};
    ms_path_view triangle = view(&path);
    fill(triangle, NULL, aa);
    assert(alpha(0, 0) == 255 && alpha(3, 4) == 96 && !alpha(4, 4));
    memcpy(before, pixels, sizeof pixels);
    assert(ms_clear(&dst, 0) == MS_OK);
    fill(triangle, &triangle, aa);
    assert(!memcmp(before, pixels, sizeof pixels));
    assert(ms_clear(&dst, 0) == MS_OK);
    rect(&clip, 0, 0, 6, 6);
    rect(&clip, 1, 1, 2, 2);
    ms_path_view mask = view(&clip);
    mask.rule = MS_EVEN_ODD;
    assert(ms_translate(&mask.matrix, 1, 0) == MS_OK);
    ms_rect scissor = {0, 1, 5, H};
    assert(ms_fill_path(&dst, &triangle, aa, &scissor, &mask, edges, 256) == MS_OK);
    assert(!alpha(0, 1) && !alpha(1, 0) && alpha(1, 1) == 255 && !alpha(2, 1));
    assert(!alpha(5, 1) && alpha(3, 4) == 96 && !alpha(1, 6));
    reset();
    rect(&path, 0, 0, 8, 8);
    fill(view(&path), &mask, white);
    assert(!alpha(1, 1));
}

/* Independent rightward ray test against original polygon vertices. */
static int sample(const ms_point *v, int count, double x, double y, ms_fill_rule rule)
{
    int winding = 0;
    for (int i = 0; i < count; ++i) {
        ms_point a = v[i], b = v[(i + 1) % count];
        if ((a.y > y) == (b.y > y))
            continue;
        double crossing = a.x + (y - a.y) * (b.x - a.x) / (b.y - a.y);
        if (crossing > x)
            winding += b.y > a.y ? 1 : -1;
    }
    return rule == MS_NONZERO ? winding != 0 : winding % 2 != 0;
}

static unsigned random_word(void)
{
    static uint32_t state = 0x11335577;
    state = state * 1664525u + 1013904223u;
    return state >> 8;
}

static void polygons(void)
{
    for (int trial = 0; trial < 100; ++trial) {
        reset();
        ms_point v[9];
        for (int i = 0; i < 9; ++i) {
            float x = (int)(random_word() % 100) - 14;
            float y = (int)(random_word() % 22) - 5;
            v[i] = (ms_point){x, y};
            assert((i ? ms_line_to(&path, x, y) : ms_move_to(&path, x, y)) == MS_OK);
        }
        ms_path_view shape = view(&path);
        shape.rule = trial & 1 ? MS_EVEN_ODD : MS_NONZERO;
        ms_style style = white;
        style.antialias = trial & 2;
        fill(shape, NULL, style);
        int n = style.antialias ? 4 : 1;
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x) {
                int hits = 0;
                for (int j = 0; j < n; ++j)
                    for (int i = 0; i < n; ++i)
                        hits += sample(v, 9, x + (i + 0.5) / n, y + (j + 0.5) / n, shape.rule);
                assert(alpha(x, y) == (unsigned)((255 * hits + n * n / 2) / (n * n)));
            }
    }
}

static void errors(void)
{
    reset();
    memcpy(before, pixels, sizeof pixels);
    assert(ms_line_to(&path, 1, 2) == MS_INVALID);
    assert(ms_move_to(&path, NAN, 2) == MS_RANGE);
    assert(ms_close(&path) == MS_INVALID);
    rect(&path, 0, 0, 8, 8);
    ms_path_view shape = view(&path);
    assert(ms_close(&path) == MS_INVALID);
    path.capacity = path.count;
    assert(ms_move_to(&path, 0, 0) == MS_NOMEM);
    path.capacity = 40;
    assert(ms_fill_path(&dst, &shape, white, NULL, NULL, edges, 1) == MS_NOMEM);
    assert(ms_fill_path(&dst, &shape, white, NULL, &shape, edges, 3) == MS_NOMEM);
    assert(ms_fill_path(&dst, &shape, white, NULL, NULL, (ms_edge *)commands, 4) == MS_ALIAS);
    assert(ms_fill_path(&dst, &shape, white, NULL, NULL, (ms_edge *)(pixels + 4), 4) == MS_ALIAS);
    assert(ms_fill_path(&dst, &shape, white, NULL, NULL, edges, SIZE_MAX) == MS_RANGE);
    commands[1].verb = (ms_verb)99;
    assert(ms_fill_path(&dst, &shape, white, NULL, NULL, edges, 256) == MS_INVALID);
    commands[1].verb = MS_LINE;
    commands[1].points[0].x = INFINITY;
    assert(ms_fill_path(&dst, &shape, white, NULL, NULL, edges, 256) == MS_RANGE);
    commands[1].points[0].x = 8;
    ms_path_view bad = shape;
    bad.rule = (ms_fill_rule)7;
    assert(ms_fill_path(&dst, &shape, white, NULL, &bad, edges, 256) == MS_INVALID);
    bad = shape;
    bad.matrix.a = 5000;
    assert(ms_fill_path(&dst, &shape, white, NULL, &bad, edges, 256) == MS_RANGE);
    assert(ms_fill_path(&dst, &shape, white, NULL, NULL, NULL, 0) == MS_INVALID);
    ms_style stroke = white;
    stroke.width = 1;
    assert(ms_fill_path(&dst, &shape, stroke, NULL, NULL, edges, 256) == MS_INVALID);
    path.count = 41;
    assert(ms_fill_path(&dst, &shape, white, NULL, NULL, edges, 256) == MS_INVALID);
    assert(!memcmp(before, pixels, sizeof pixels));
    reset();
    assert(ms_move_to(&path, 0, 0) == MS_OK);
    assert(ms_cubic_to(&path, 16384, 16384, -16384, -16384, 1, 1) == MS_OK);
    assert(ms_fill_path(&dst, &shape, white, NULL, NULL, edges, 4) == MS_NOMEM);
    assert(!memcmp(before, pixels, sizeof pixels));
}

int main(void)
{
    memset(pixels, 0xa5, sizeof pixels);
    assert(ms_wrap(&dst, pixels + 1, STRIDE * (H - 1) + W * 4, W, H, STRIDE) == MS_OK);
    winding();
    transforms();
    curves();
    clipping();
    polygons();
    errors();
    for (int y = 0; y < H; ++y)
        for (int i = W * 4; i < STRIDE; ++i)
            assert(pixels[1 + y * STRIDE + i] == 0xa5);
    assert(pixels[0] == 0xa5 && pixels[sizeof pixels - 1] == 0xa5);
    ms_destroy(&dst);
    puts("MiniSkia paths passed");
}
