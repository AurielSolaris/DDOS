#ifndef EDOS_CONSOLE_STATE_H
#define EDOS_CONSOLE_STATE_H

#include "kernel/task/context.h"

struct console_state {
    uint8_t key, console_escape;
    bool console_cr, console_reverse;
    uint16_t console_row, console_col;
    uint8_t console_mode[36];
};

void console_bind(struct console_state *storage);

#endif
