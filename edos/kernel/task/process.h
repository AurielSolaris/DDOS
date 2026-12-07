#ifndef EDOS_INTERNAL_KERNEL_TASK_PROCESS_H
#define EDOS_INTERNAL_KERNEL_TASK_PROCESS_H

#include "kernel/task/context.h"

int fork_task(struct process *parent);
int wait_child(struct process *parent);
void finish_task(struct process *p, unsigned status);
unsigned task_capacity_kib(void);
unsigned task_mapped_kib(const struct process *task);
int process_status(struct process *caller, uint32_t address);

struct process *task_at(unsigned slot);
unsigned task_new_slot(void);
uint32_t task_next_pid(void);
void task_begin(uint32_t initial_pid);
void task_refresh_time(void);
void task_charge(struct process *task, uint32_t started);
uint32_t task_now(void);

#endif
