#ifndef EDOS_PRIVATE_DOS_LOADER_H
#define EDOS_PRIVATE_DOS_LOADER_H

#include <stdbool.h>
#include <edos/dos.h>

bool dos_load(const char *, const char *, uint8_t *, struct dos_start *);
void dos_files_begin(uint32_t directory);
void dos_file_interrupt(struct dos_frame *, uint8_t *);

#endif
