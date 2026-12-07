#ifndef EDOS_INTERNAL_KERNEL_MM_USER_MEMORY_H
#define EDOS_INTERNAL_KERNEL_MM_USER_MEMORY_H

#include "kernel/task/context.h"

uint8_t *task_user_span(struct process *p, uint32_t address, uint32_t size, bool writable);
int copy_path(struct process *p, uint32_t address, char path[256]);
uint32_t set_brk(struct process *p, uint32_t requested);
int protect_pages(struct process *p, uint32_t address, unsigned length, unsigned prot);
int mmap2(struct process *p, uint32_t address, uint32_t length, unsigned protection, unsigned flags,
              unsigned descriptor, uint32_t offset_pages);

int unmap_pages(struct process *p, uint32_t address, uint32_t length);

#endif
