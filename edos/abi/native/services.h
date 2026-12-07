#ifndef EDOS_INTERNAL_ABI_NATIVE_SERVICES_H
#define EDOS_INTERNAL_ABI_NATIVE_SERVICES_H

#include "kernel/task/context.h"

int native_service_call(struct process *p);

#endif
