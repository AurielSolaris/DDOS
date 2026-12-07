#include <ddos/bsd_process.h>

#include <errno.h>
#include <string.h>

int ddos_bsd_getprocs(struct ddos_kinfo_snapshot *snapshot)
{
    struct ddos_process_status native;
    int result = ddos_process_snapshot(&native);
    if (result < 0) {
        errno = -result;
        return -1;
    }
    if (native.task_count > DDOS_PROCESS_SLOTS) {
        errno = EIO;
        return -1;
    }
    snapshot->count = native.task_count;
    snapshot->uptime_millis = native.uptime_millis;
    snapshot->busy_millis = native.busy_millis;
    snapshot->memory_bytes = (size_t)native.task_capacity_kib * 1024;
    snapshot->used_bytes = (size_t)native.mapped_kib * 1024;
    for (unsigned i = 0; i < native.task_count; ++i) {
        const struct ddos_process_info *task = &native.tasks[i];
        struct ddos_kinfo_proc *process = &snapshot->processes[i];
        process->pid = task->pid;
        process->ppid = task->parent;
        process->runtime_millis = task->cpu_millis;
        process->rss_bytes = (size_t)task->mapped_kib * 1024;
        process->virtual_bytes = (size_t)task->reserved_kib * 1024;
        process->layer = task->layer;
        process->state = task->state == DDOS_PROCESS_RUNNING ? 'R' :
                         task->state == DDOS_PROCESS_SLEEPING ? 'S' : 'Z';
        memcpy(process->command, task->name, sizeof(process->command));
        process->command[sizeof(process->command) - 1] = '\0';
    }
    return 0;
}
