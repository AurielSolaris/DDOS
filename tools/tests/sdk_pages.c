#include <ddos.h>

static _Alignas(4096) unsigned char pages[8][4096];
static unsigned used;

int page_count(void)
{
    int n = 0;
    for (unsigned i = used; i; i >>= 1)
        n += i & 1;
    return n;
}

long NtCall(unsigned service, uintptr_t addr, uintptr_t bytes, uintptr_t prot,
            uintptr_t flags, uintptr_t fd, uintptr_t off)
{
    (void)fd;
    (void)off;
    if (!bytes || bytes > sizeof pages)
        return -12;
    unsigned count = (bytes + 4095) / 4096;
    for (unsigned i = 0; i + count <= 8; ++i) {
        unsigned mask = ((1u << count) - 1) << i;
        if (service == NtMapViewOfFilePages && !addr && prot == 3 && flags == 0x22 && !(used & mask)) {
            used |= mask;
            memset(pages[i], 0, count * 4096);
            return (long)pages[i];
        }
        if (service == NtUnmapViewOfFile && addr == (uintptr_t)pages[i] && (used & mask) == mask) {
            used &= ~mask;
            return 0;
        }
    }
    return -12;
}
