#ifndef EDOS_INTERNAL_KERNEL_TASK_SIGNALS_H
#define EDOS_INTERNAL_KERNEL_TASK_SIGNALS_H

#include "kernel/task/context.h"

int signal_mask(struct process *p, unsigned how, uint32_t new_mask, uint32_t old_mask, uint32_t size);
int signal_action(struct process *p, unsigned number, uint32_t action_address, uint32_t old_address, uint32_t size);
int signal_send(struct process *p, int target, unsigned number);
unsigned pending_signal(struct process *p);
void deliver_signal(struct process *p, unsigned number);
int signal_return(struct process *p);

#endif
