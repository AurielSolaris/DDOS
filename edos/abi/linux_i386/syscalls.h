#ifndef EDOS_INTERNAL_ABI_LINUX_I386_SYSCALLS_H
#define EDOS_INTERNAL_ABI_LINUX_I386_SYSCALLS_H

#include "kernel/task/context.h"

int linux_i386_call(struct process *p);

bool linux_i386_exit(const struct native_frame *frame, unsigned *status);
bool linux_i386_restart(struct process *task);

#endif
