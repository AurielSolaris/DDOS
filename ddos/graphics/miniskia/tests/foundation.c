/* SPDX-License-Identifier: Apache-2.0 */
#include "miniskia.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void colors(void)
{
    unsigned char src[4], dst[4];
    ms_surface s = {0}, d = {0};
    assert(ms_wrap(&s, src, 4, 1, 1, 4) == MS_OK);
    assert(ms_wrap(&d, dst, 4, 1, 1, 4) == MS_OK);
    for (unsigned a = 0; a < 256; ++a) {
        for (unsigned c = 0; c < 256; ++c) {
            unsigned p = (a * c + 127) / 255;
            assert(ms_premultiply((a << 24) | c * 0x010101u) == (a << 24 | p * 0x010101u));
            src[0] = a;
            src[1] = p;
            src[2] = 0;
            src[3] = a;
            memset(dst, c, 4);
            assert(ms_blit(&d, 0, 0, &s, (ms_rect){0,0,1,1}, MS_SRC_OVER) == MS_OK);
            unsigned tail = c * (256 - a) / 256;
            for (int i = 0; i < 4; ++i)
                assert(dst[i] == src[i] + tail);
        }
    }
    /* Mixed channels with a half-transparent source and nonopaque destination. */
    assert(ms_clear(&s, 0x80ff8040) == MS_OK);
    assert(ms_clear(&d, 0x400080ff) == MS_OK);
    assert(ms_blit(&d, 0, 0, &s, (ms_rect){0,0,1,1}, MS_SRC_OVER) == MS_OK);
    assert(memcmp(dst, (unsigned char[]){64,80,128,160}, 4) == 0);
    ms_destroy(&s);
    ms_destroy(&d);
}

static void rows(void)
{
    unsigned char buf[20], out[19];
    memset(buf, 0xcd, sizeof buf);
    ms_surface s = {0};
    assert(ms_wrap(&s, buf + 1, 17, 2, 2, 9) == MS_OK);
    assert(ms_clear(&s, 0x80ff8040) == MS_OK);
    const unsigned char expected[] = {0xcd,32,64,128,128,32,64,128,128,0xcd,
                                      32,64,128,128,32,64,128,128,0xcd,0xcd};
    assert(memcmp(buf, expected, sizeof buf) == 0);
    ms_rect all = {-5,-5,7,7};
    memset(out, 0xaa, sizeof out);
    assert(ms_export(&s, all, out+1, 16, 9, MS_BGRX8) == MS_RANGE);
    assert(ms_export(&s, all, out+1, 17, 9, 9) == MS_INVALID);
    assert(ms_export(&s, all, buf+2, 17, 9, MS_RGBX8) == MS_ALIAS);
    for (size_t i = 0; i < sizeof out; ++i)
        assert(out[i] == 0xaa);
    assert(ms_export(&s, all, out+1, 17, 9, MS_RGBX8) == MS_OK);
    assert(memcmp(out, (unsigned char[]){0xaa,128,64,32,0,128,64,32,0,0xaa,
                                        128,64,32,0,128,64,32,0,0xaa}, 19) == 0);
    buf[10] = 7;
    assert(ms_export(&s, (ms_rect){0,1,1,2}, out, 4, 4, MS_BGRX8) == MS_OK);
    assert(memcmp(out, (unsigned char[]){7,64,128,0}, 4) == 0);
    ms_destroy(&s);
    assert(buf[10] == 7);
}

static void geometry(void)
{
    unsigned char src[36], dst[42], want[42];
    for (unsigned i = 0; i < sizeof src; ++i)
        src[i] = i;
    ms_surface s = {0}, d = {0};
    assert(ms_wrap(&s, src, 36, 3, 3, 12) == MS_OK);
    assert(ms_wrap(&d, dst, 42, 3, 3, 14) == MS_OK);
    ms_rect r = {0,0,3,3}, clip;
    assert(ms_clip(&clip, r, (ms_rect){1,-1,9,2}) == MS_OK);
    assert(clip.left == 1 && !clip.top && clip.right == 3 && clip.bottom == 2);
    assert(ms_clip(&clip, r, (ms_rect){3,1,4,2}) == MS_OK);
    assert(!clip.left && !clip.top && !clip.right && !clip.bottom);
    assert(ms_clip(NULL, r, r) == MS_INVALID);
    assert(ms_blit(&s, 0, 0, &s, r, MS_SRC) == MS_ALIAS);
    assert(ms_blit(&d, 0, 0, &s, r, 99) == MS_INVALID);
    int32_t edges[] = {INT32_MIN,-3,-1,0,1,2,3,INT32_MAX};
    for (unsigned i = 0; i < 8; ++i)
        for (unsigned j = 0; j < 8; ++j)
            for (unsigned k = 0; k < 8; ++k)
                for (unsigned l = 0; l < 8; ++l)
                    for (unsigned pos = 0; pos < 64; ++pos) {
                        ms_rect a = {edges[i],edges[j],edges[k],edges[l]};
                        int32_t x = edges[pos / 8], y = edges[pos % 8];
                        memset(want, 0xee, sizeof want);
                        memset(dst, 0xee, sizeof dst);
                        for (int v = 0; v < 3; ++v)
                            for (int u = 0; u < 3; ++u) {
                                int64_t sx = (int64_t)a.left + u - x;
                                int64_t sy = (int64_t)a.top + v - y;
                                if (u >= x && v >= y && sx >= 0 && sy >= 0 &&
                                    sx < a.right && sy < a.bottom && sx < 3 && sy < 3)
                                    memcpy(want + v*14 + u*4, src + sy*12 + sx*4, 4);
                            }
                        assert(ms_blit(&d, x, y, &s, a, MS_SRC) == MS_OK);
                        assert(memcmp(dst, want, sizeof dst) == 0);
                    }
}

static void *allocate(void *ctx, size_t bytes)
{
    int *count = ctx;
    if (!*count)
        return NULL;
    ++*count;
    void *p = malloc(bytes);
    assert(p && bytes == 24);
    return memset(p, 255, bytes);
}

static void release(void *ctx, void *p)
{
    --*(int *)ctx;
    free(p);
}

static void lifetime(void)
{
    ms_surface s = {0};
    unsigned char buf[32];
    int count = 0;
    ms_allocator a = {&count, allocate, release};
    assert(ms_wrap(NULL, buf, 32, 1, 1, 4) == MS_INVALID);
    assert(ms_wrap(&s, &s, sizeof s, 1, 1, 4) == MS_ALIAS);
    assert(ms_wrap(&s, NULL, 32, 1, 1, 4) == MS_INVALID);
    assert(ms_wrap(&s, buf, 32, 0, 1, 4) == MS_RANGE);
    assert(ms_wrap(&s, buf, 32, 1, -1, 4) == MS_RANGE);
    assert(ms_wrap(&s, buf, 32, 2, 1, 7) == MS_RANGE);
    assert(ms_wrap(&s, buf, 32, 1, 2, SIZE_MAX) == MS_RANGE);
    assert(ms_wrap(&s, buf, 15, 2, 2, 8) == MS_RANGE);
    assert(ms_create(&s, INT32_MAX, 2, a) == MS_RANGE);
    assert(ms_create(&s, 1, INT32_MAX, a) == MS_RANGE);
    assert(ms_create(&s, 2, 3, (ms_allocator){0}) == MS_INVALID);
    assert(ms_create(&s, 2, 3, a) == MS_NOMEM && !s.pixels);
    count = 1;
    assert(ms_create(&s, 2, 3, a) == MS_OK);
    assert(s.capacity == 24 && s.stride == 8 && count == 2);
    assert(memcmp(s.pixels, (unsigned char[24]){0}, 24) == 0);
    assert(ms_wrap(&s, buf, 32, 2, 2, 8) == MS_INVALID);
    assert(ms_create(&s, 2, 3, a) == MS_INVALID);
    s.capacity--;
    assert(ms_clear(&s, 1) == MS_RANGE);
    s.capacity++;
    ms_destroy(&s);
    ms_destroy(&s);
    assert(!s.pixels && count == 1);
    assert(ms_clear(&s, 1) == MS_INVALID);
}

int main(void)
{
    lifetime();
    colors();
    rows();
    geometry();
    puts("MiniSkia foundation passed");
}
