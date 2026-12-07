#ifndef EDOS_FILE_STATE_H
#define EDOS_FILE_STATE_H

#include "kernel/task/context.h"

#include "kernel/io/files.h"

struct file_state {
    struct file files[FILE_COUNT];
    char tmp_name[32];
    uint8_t tmp_data[256];
    unsigned tmp_size;
};

void files_bind(struct file_state *storage);

#endif
