#ifndef EDOS_INTERNAL_KERNEL_SECURITY_DOAS_H
#define EDOS_INTERNAL_KERNEL_SECURITY_DOAS_H

#include "kernel/task/context.h"

int doas_exec(struct process *p, uint32_t command_address, uint32_t device_address,
                     uint32_t dos_address);

#endif
