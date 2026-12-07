#ifndef EDOS_INTERNAL_ABI_DOS_SERVICES_H
#define EDOS_INTERNAL_ABI_DOS_SERVICES_H

#include "kernel/task/context.h"

int native_dos_load(struct process *p, const struct native_frame *r);
int native_dos_call(struct process *p, const struct native_frame *r);

#endif
