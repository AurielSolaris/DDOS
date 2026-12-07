#ifndef EDOS_TASK_TABLE_H
#define EDOS_TASK_TABLE_H

#include "kernel/task/context.h"

struct task_table {
    struct process tasks[TASKS];
    uint32_t next_pid, now, busy_millis;
};

void tasks_bind(struct task_table *storage);

#endif
