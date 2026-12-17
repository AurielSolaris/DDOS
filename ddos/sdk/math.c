/* Native binary32 helpers. No external math runtime or lookup tables. */
#include "ddos.h"
#include <float.h>

_Static_assert(FLT_RADIX == 2 && FLT_MANT_DIG == 24 && FLT_MAX_EXP == 128 &&
               sizeof(float) == 4, "IEEE binary32 required");

union binary32 { float value; uint32_t bits; };

float fabsf(float x)
{
    union binary32 n = {x};
    n.bits &= 0x7fffffff;
    return n.value;
}

float floorf(float x)
{
    if (!(fabsf(x) < 0x1p23f) || x == 0)
        return x;
    int i = (int)x;
    return (float)(i - (x < i));
}

float ceilf(float x)
{
    return -floorf(-x);
}

float sqrtf(float x)
{
    union binary32 n = {x};
    if (x == 0 || x != x || n.bits == 0x7f800000)
        return x;
    if (x < 0) {
        errno = 33;
        return __builtin_nanf("");
    }

    /* Normalize to an even exponent, then find the nearest 24-bit
     * significand by comparing exact integer squares. */
    int exponent = (int)(n.bits >> 23) - 127;
    uint32_t m = n.bits & 0x7fffff;
    if (exponent == -127) {
        ++exponent;
        while (m < 0x800000) {
            m <<= 1;
            --exponent;
        }
    } else {
        m |= 0x800000;
    }
    if (exponent % 2) {
        m <<= 1;
        --exponent;
    }
    uint64_t target = (uint64_t)m << 23;
    uint32_t root = 0;
    for (uint32_t bit = 1u << 23; bit; bit >>= 1) {
        uint32_t candidate = root | bit;
        if ((uint64_t)candidate * candidate <= target)
            root = candidate;
    }
    if (target - (uint64_t)root * root > root)
        ++root;
    n.bits = ((uint32_t)(exponent / 2 + 126) << 23) + root;
    return n.value;
}

/* Multiply a positive binary32 significand by floor(2^192 * 2/pi).
 * Read the quadrant and 60 fractional bits around the binary point.
 * This avoids casting large angles to int or losing their remainder. */
static double reduce_angle(float x, unsigned *quadrant)
{
    static const uint32_t factor[] = {
        0x3c439041, 0xdb629599, 0xf534ddc0, 0xfc2757d1, 0x4e441529, 0xa2f9836e
    };
    union binary32 n = {x};
    uint32_t m = (n.bits & 0x7fffff) | 0x800000;
    uint32_t digits[7];
    uint64_t carry = 0;
    for (unsigned i = 0; i < 6; ++i) {
        carry += (uint64_t)m * factor[i];
        digits[i] = (uint32_t)carry;
        carry >>= 32;
    }
    digits[6] = (uint32_t)carry;
    unsigned point = 192 + 23 + 127 - (n.bits >> 23);
    uint64_t window = 0;
    for (unsigned i = point + 2; i > point - 60;) {
        --i;
        window = (window << 1) | ((digits[i / 32] >> (i % 32)) & 1);
    }
    unsigned nearest = (unsigned)((window + (1ull << 59)) >> 60);
    *quadrant = nearest & 3;
    int64_t fraction = (int64_t)window - ((int64_t)nearest << 60);
    return (double)fraction * (0x1.921fb54442d18p0 * 0x1p-60);
}

static float trig(float x, unsigned cosine)
{
    float magnitude = fabsf(x);
    if (!(magnitude <= FLT_MAX))
        return x - x;
    if (!x)
        return cosine ? 1.0f : x;
    unsigned quadrant = 0;
    double r = magnitude;
    if (r > 0.7853981633974483)
        r = reduce_angle(magnitude, &quadrant);
    quadrant = (quadrant + cosine) & 3;
    /* Sine or cosine series on [-pi/4, pi/4]. */
    unsigned odd = !(quadrant & 1);
    double term = odd ? r : 1.0;
    double sum = term;
    for (unsigned k = 2 + odd; k <= 15; k += 2) {
        term *= -r * r / (k * (k - 1));
        sum += term;
    }
    if ((quadrant >= 2) != (!cosine && x < 0))
        sum = -sum;
    return (float)sum;
}

float sinf(float x) { return trig(x, 0); }
float cosf(float x) { return trig(x, 1); }
