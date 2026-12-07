#ifndef EDOS_INTERNAL_KERNEL_STARTUP_DESKTOP_H
#define EDOS_INTERNAL_KERNEL_STARTUP_DESKTOP_H

#include "kernel/task/context.h"

int desktop_status(struct process *caller, uint32_t address);
int start_desktop(struct process *owner);
int desktop_step(const char *app);
void stop_desktop(int result);

void desktop_prepare(bool init);
void desktop_attach(struct process *server, bool launch_manager);
bool desktop_running(void);
bool desktop_has_owner(void);
bool desktop_is_server(const struct process *task);
bool desktop_uses_sse2(void);
int desktop_control(struct process *p);

#endif
