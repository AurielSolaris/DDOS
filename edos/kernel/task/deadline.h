#ifndef EDOS_INTERNAL_KERNEL_TASK_DEADLINE_H
#define EDOS_INTERNAL_KERNEL_TASK_DEADLINE_H

#include "kernel/task/context.h"

bool timeout(struct process *p, int32_t millis);

#endif
