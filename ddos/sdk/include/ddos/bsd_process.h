#ifndef DDOS_BSD_PROCESS_H
#define DDOS_BSD_PROCESS_H

#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

#include <ddos/process_status.h>

struct ddos_kinfo_proc {
    pid_t pid, ppid;
    uint32_t runtime_millis;
    size_t rss_bytes, virtual_bytes;
    unsigned layer;
    char state;
    char command[20];
};

struct ddos_kinfo_snapshot {
    uint32_t uptime_millis, busy_millis;
    size_t memory_bytes, used_bytes;
    unsigned count;
    struct ddos_kinfo_proc processes[DDOS_PROCESS_SLOTS];
};

int ddos_bsd_getprocs(struct ddos_kinfo_snapshot *snapshot);

#endif
