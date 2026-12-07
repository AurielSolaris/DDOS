#ifndef EDOS_DESKTOP_STATE_H
#define EDOS_DESKTOP_STATE_H

#include "kernel/task/context.h"
#include <edos/desktop_status.h>

struct desktop_state {
    uint32_t installed_kib;
    struct process *desktop_server, *desktop_manager, *desktop_owner;
    bool launch_manager, init;
    uint8_t ui_scale;
    char ui_font[DDOS_FONT_PATH];
    struct ddos_graphics_status graphics;
};

void desktop_bind(struct desktop_state *storage);

#endif
