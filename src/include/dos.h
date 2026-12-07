#ifndef DDOS_DOS_H
#define DDOS_DOS_H

#include <stdbool.h>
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

bool dos_load(const char *, const char *, uint8_t *, struct dos_start *);
void dos_files_begin(uint32_t directory);
void dos_file_interrupt(struct dos_frame *, uint8_t *);

#endif
