#ifndef EDOS_INTERNAL_ABI_LINUX_I386_SYSCALLS_H
#define EDOS_INTERNAL_ABI_LINUX_I386_SYSCALLS_H

#include "kernel/task/context.h"

unsigned linux_i386_translate(unsigned number);
int linux_socketcall(struct process *p, unsigned op, unsigned address);

#endif
