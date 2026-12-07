#include "bytes.h"
#include "kernel/memory_ops.h"
#include "kernel/mm/user_memory.h"
#include "kernel/task/process.h"
#include "kernel/task/signals.h"

int signal_mask(struct process *p, unsigned how, uint32_t new_mask, uint32_t old_mask, uint32_t size)
{
    if (size != 8 || (new_mask && how > 2))
        return -EINVAL;
    const uint8_t *set = new_mask ? task_user_span(p, new_mask, 8, false) : 0;
    uint8_t *old = old_mask ? task_user_span(p, old_mask, 8, true) : 0;
    if ((new_mask && !set) || (old_mask && !old))
        return -EFAULT;
    uint32_t bits[2];
    if (set) {
        bits[0] = read32(set);
        bits[1] = read32(set + 4);
    }
    for (unsigned i = 0; i < 2; ++i) {
        if (old)
            write32(old + i * 4, p->mask[i]);
        if (set)
            p->mask[i] = how == 0 ? p->mask[i] | bits[i] :
                         how == 1 ? p->mask[i] & ~bits[i] : bits[i];
    }
    p->mask[0] &= ~((1u << (SIGKILL - 1)) | (1u << (SIGSTOP - 1)));
    return 0;
}

int signal_action(struct process *p, unsigned number, uint32_t action_address, uint32_t old_address, uint32_t size)
{
    if (size != 8 || !number || number >= 32 ||
        (action_address && (number == SIGKILL || number == SIGSTOP)))
        return -EINVAL;
    const uint8_t *set = action_address ? task_user_span(p, action_address, 20, false) : 0;
    uint8_t *old = old_address ? task_user_span(p, old_address, 20, true) : 0;
    if ((action_address && !set) || (old_address && !old))
        return -EFAULT;
    struct signal_action *action = &p->actions[number];
    struct signal_action next;
    if (set) {
        copy((uint8_t *)&next, set, sizeof(next));
        if (next.flags & ~(SA_RESTORER | SA_RESTART | 1u))
            return -EINVAL;
        if (next.handler > 1 && (!(next.flags & SA_RESTORER) ||
            !task_user_span(p, next.handler, 1, false) || !task_user_span(p, next.restorer, 1, false)))
            return -EFAULT;
    }
    if (old)
        copy(old, (const uint8_t *)action, sizeof(*action));
    if (set)
        copy((uint8_t *)action, (const uint8_t *)&next, sizeof(next));
    return 0;
}

int signal_send(struct process *p, int target, unsigned number)
{
    if (number >= 32 || number == SIGSTOP)
        return -EINVAL;
    if (target == INT32_MIN)
        return -ESRCH;
    bool found = false;
    for (unsigned i = 0; i < TASKS; ++i) {
        struct process *other = task_at(i);
        if (other->state == FREE || other->state == ZOMBIE)
            continue;
        bool match = target > 0 ? other->pid == (unsigned)target :
                     target == -1 ? other != p && other->pid != 1 :
                     other->group == (target ? (unsigned)-target : p->group);
        if (!match)
            continue;
        found = true;
        if (number)
            other->pending |= 1u << (number - 1);
    }
    return found ? 0 : -ESRCH;
}

unsigned pending_signal(struct process *p)
{
    uint32_t allowed = p->pending & ~p->mask[0];
    if (allowed & (1u << (SIGKILL - 1)))
        return SIGKILL;
    if (p->in_signal)
        return 0;
    for (unsigned i = 1; i < 32; ++i) {
        uint32_t bit = 1u << (i - 1);
        if (!(allowed & bit))
            continue;
        unsigned handler = p->actions[i].handler;
        if (handler == 1 || (!handler && (i == SIGCHLD || i == SIGCONT || i == 23 || i == 28))) {
            p->pending &= ~bit;
            continue;
        }
        return i;
    }
    return 0;
}

void deliver_signal(struct process *p, unsigned number)
{
    struct signal_action *action = &p->actions[number];
    uint32_t bit = 1u << (number - 1);
    p->pending &= ~bit;
    if (!action->handler) {
        finish_task(p, number);
        return;
    }
    struct native_frame *frame = &p->space.frame;
    uint32_t stack = ((frame->esp - 8) & ~15u) - 4;
    uint8_t *out = task_user_span(p, stack, 8, true);
    if (!out) {
        finish_task(p, 11);
        return;
    }
    copy((uint8_t *)&p->saved_frame, (const uint8_t *)frame, sizeof(*frame));
    copy(p->saved_fpu, p->space.fpu, sizeof(p->saved_fpu));
    for (unsigned i = 0; i < 2; ++i) {
        p->saved_mask[i] = p->mask[i];
        p->mask[i] |= action->mask[i];
    }
    p->mask[0] = (p->mask[0] | bit) &
                 ~((1u << (SIGKILL - 1)) | (1u << (SIGSTOP - 1)));
    p->in_signal = true;
    write32(out, action->restorer);
    write32(out + 4, number);
    frame->esp = stack;
    frame->eip = action->handler;
}

int signal_return(struct process *p)
{
    if (!p->in_signal)
        return -EINVAL;
    copy((uint8_t *)&p->space.frame, (const uint8_t *)&p->saved_frame, sizeof(p->saved_frame));
    copy(p->space.fpu, p->saved_fpu, sizeof(p->saved_fpu));
    p->mask[0] = p->saved_mask[0];
    p->mask[1] = p->saved_mask[1];
    p->in_signal = false;
    return RESUMED;
}
