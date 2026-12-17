#ifndef DDOS_PROCESS_STATUS_H
#define DDOS_PROCESS_STATUS_H

#include <edos/services.h>

#include <stdint.h>

enum {
    DDOS_GET_PROCESS_STATUS = NtGetProcessStatus,
    DDOS_PROCESS_SLOTS = 24,
    DDOS_PROCESS_RUNNING = 1, DDOS_PROCESS_SLEEPING = 2, DDOS_PROCESS_ZOMBIE = 3,
};

struct ddos_process_info {
    uint32_t pid, parent, cpu_millis, mapped_kib, reserved_kib, state, layer;
    char name[20];
};

struct ddos_process_status {
    uint32_t uptime_millis, busy_millis, task_capacity_kib, mapped_kib, task_count;
    struct ddos_process_info tasks[DDOS_PROCESS_SLOTS];
};

#endif
