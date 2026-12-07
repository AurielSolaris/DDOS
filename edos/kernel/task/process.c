#include "bytes.h"
#include "kernel/io/files.h"
#include "kernel/memory_ops.h"
#include "kernel/mm/user_memory.h"
#include "kernel/startup/desktop.h"
#include "kernel/task/process.h"
#include "kernel/task/process_state.h"
#include <edos/process_status.h>

static struct task_table *state;

void tasks_bind(struct task_table *storage)
{
    state = storage;
}

int fork_task(struct process *parent)
{
    if (parent->space.size > NATIVE_PAGES * NATIVE_PAGE)
        return -ENOMEM;
    unsigned slot = task_new_slot();
    if (slot == TASKS)
        return -EAGAIN;
    struct process *child = &state->tasks[slot];
    copy((uint8_t *)child, (const uint8_t *)parent, sizeof(*child));
    native_space_init(&child->space, slot, false);
    copy(child->space.image, parent->space.image, parent->space.size);
    child->space.frame.eax = 0;
    child->pid = task_next_pid();
    child->parent = parent->pid;
    child->tid_address = 0;
    child->can_power = false;
    child->may_doas = false;
    child->pending = 0;
    child->cpu_millis = 0;
    child->deadline_set = false;
    for (unsigned i = 0; i < FD_COUNT; ++i) {
        struct file *file = fd(child, i);
        if (file)
            ++file->refs;
    }
    return child->pid;
}

int wait_child(struct process *parent)
{
    const struct native_frame *r = &parent->space.frame;
    int target = r->ebx;
    /* WUNTRACED is accepted because the runtime has no stopped tasks. */
    if ((target <= 0 && target != -1) || (r->edx & ~3u))
        return -EINVAL;
    uint8_t *status = r->ecx ? task_user_span(parent, r->ecx, 4, true) : 0;
    uint8_t *usage = r->esi ? task_user_span(parent, r->esi, 72, true) : 0;
    if ((r->ecx && !status) || (r->esi && !usage))
        return -EFAULT;
    bool found = false;
    for (unsigned i = 0; i < TASKS; ++i) {
        struct process *child = &state->tasks[i];
        if (child->state == FREE || child->parent != parent->pid ||
            (target != -1 && (uint32_t)target != child->pid))
            continue;
        found = true;
        if (child->state != ZOMBIE)
            continue;
        if (status)
            write32(status, child->status);
        if (usage)
            zero(usage, 72);
        child->state = FREE;
        return child->pid;
    }
    if (!found)
        return -ECHILD;
    if (!(r->edx & 1))
        parent->state = WAIT_CHILD;
    return 0;
}

void finish_task(struct process *p, unsigned status)
{
    uint8_t *tid = p->tid_address ? task_user_span(p, p->tid_address, 4, true) : 0;
    if (tid)
        write32(tid, 0);
    for (unsigned i = 0; i < FD_COUNT; ++i)
        close_fd(p, i);
    p->status = status;
    p->state = ZOMBIE;
    for (unsigned i = 0; i < TASKS; ++i) {
        struct process *other = &state->tasks[i];
        if (other->state == FREE)
            continue;
        if (other->parent == p->pid)
            other->parent = state->tasks[0].pid;
        if (other->pid == p->parent && other->pid != p->pid) {
            other->pending |= 1u << (SIGCHLD - 1);
            if (other->state == WAIT_CHILD) {
                other->state = RUNNABLE;
                other->space.frame.eax = wait_child(other);
            }
        }
    }
}

unsigned task_capacity_kib(void)
{
    return (TASKS * NATIVE_PAGES + (desktop_running() ? NATIVE_MAX_PAGES - NATIVE_PAGES : 0))
           * (NATIVE_PAGE / 1024);
}

unsigned task_mapped_kib(const struct process *task)
{
    unsigned mapped = 0;
    for (unsigned page = 0; page < task->space.capacity / NATIVE_PAGE; ++page)
        if (task->space.access[page] & 1)
            mapped += NATIVE_PAGE / 1024;
    return mapped;
}

int process_status(struct process *caller, uint32_t address)
{
    struct ddos_process_status status;
    uint8_t *output = task_user_span(caller, address, sizeof(status), true);
    if (!output)
        return -EFAULT;

    zero(&status, sizeof(status));
    status.uptime_millis = state->now;
    status.busy_millis = state->busy_millis;
    status.task_capacity_kib = task_capacity_kib();
    for (unsigned i = 0; i < TASKS; ++i) {
        const struct process *task = &state->tasks[i];
        if (task->state == FREE)
            continue;
        struct ddos_process_info *info = &status.tasks[status.task_count++];
        info->pid = task->pid;
        info->parent = task->parent;
        info->cpu_millis = task->cpu_millis;
        info->layer = task->space.frame.cs & 3;
        if (task->state != ZOMBIE) {
            info->mapped_kib = task_mapped_kib(task);
            info->reserved_kib = task->space.capacity / 1024;
        }
        info->state = task->state == RUNNABLE ? DDOS_PROCESS_RUNNING :
                      task->state == ZOMBIE ? DDOS_PROCESS_ZOMBIE : DDOS_PROCESS_SLEEPING;
        copy((uint8_t *)info->name, (const uint8_t *)task->name, sizeof(info->name));
        status.mapped_kib += info->mapped_kib;
    }
    copy(output, (const uint8_t *)&status, sizeof(status));
    return 0;
}

struct process *task_at(unsigned slot)
{
    return &state->tasks[slot];
}

unsigned task_new_slot(void)
{
    unsigned slot = 0;
    while (slot < TASKS && state->tasks[slot].state != FREE)
        ++slot;
    return state->next_pid == 0x7fffffffu ? TASKS : slot;
}

uint32_t task_next_pid(void)
{
    return state->next_pid++;
}

void task_begin(uint32_t initial_pid)
{
    state->next_pid = initial_pid + 1;
}

void task_refresh_time(void)
{
    state->now = native_millis();
}

void task_charge(struct process *task, uint32_t started)
{
    task_refresh_time();
    task->cpu_millis += state->now - started;
    state->busy_millis += state->now - started;
}

uint32_t task_now(void)
{
    return state->now;
}
