#ifndef EDOS_INTERNAL_KERNEL_MEMORY_OPS_H
#define EDOS_INTERNAL_KERNEL_MEMORY_OPS_H

#include <stdbool.h>
#include <stdint.h>

static inline void zero(void *target, unsigned count)
{
    volatile uint8_t *bytes = target;
    while (count--)
        *bytes++ = 0;
}

static inline void copy(uint8_t *to, const uint8_t *from, unsigned bytes)
{
    for (unsigned i = 0; i < bytes; ++i)
        to[i] = from[i];
}

static inline bool same(const char *a, const char *b)
{
    while (*a && *a == *b) {
        ++a;
        ++b;
    }
    return *a == *b;
}

#endif
