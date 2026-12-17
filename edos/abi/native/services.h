#ifndef EDOS_INTERNAL_ABI_NATIVE_SERVICES_H
#define EDOS_INTERNAL_ABI_NATIVE_SERVICES_H

#include "kernel/io/local.h"
#include <edos/services.h>

unsigned EdosServiceNumber(unsigned number);
int NtDispatchService(struct process *p, unsigned service);
int NtSocketOperation(struct process *p, enum local_operation op, const uint32_t args[4]);
bool NtIsExit(const struct native_frame *frame, unsigned *status);
bool NtRestartService(struct process *task);
int native_service_call(struct process *p);

#endif
