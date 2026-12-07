#ifndef DDOS_DOS_H
#define DDOS_DOS_H

#include <stdint.h>

enum {
    DOS_MEMORY_BASE = 0x30000, DOS_MEMORY_SIZE = 0x10000,
    DDOS_DOS_LOAD = 0x4457, DDOS_DOS_CALL = 0x4458,
};

struct dos_frame {
    uint16_t ax, bx, cx, dx, si, di, ds, es, flags;
};

struct dos_start {
    uint16_t ip, cs, sp, ss;
};

#endif
