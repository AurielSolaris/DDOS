#ifndef DDOS_SDK_PROCESS_STATUS_H
#define DDOS_SDK_PROCESS_STATUS_H

#include <edos/process_status.h>

/* Native libc, returning zero or a negative DDOS error number. */
int ddos_process_snapshot(struct ddos_process_status *);

#endif
