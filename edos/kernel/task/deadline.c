#include "kernel/mm/user_memory.h"
#include "kernel/task/deadline.h"
#include "kernel/task/process.h"

bool timeout(struct process *p, int32_t millis)
{
    if (millis < 0)
        return false;
    if (!p->deadline_set) {
        p->deadline = task_now() + millis;
        p->deadline_set = true;
    }
    return (int32_t)(task_now() - p->deadline) >= 0;
}
