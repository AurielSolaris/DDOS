#include "kernel/task/scheduler.h"

#include "abi/linux_i386/syscalls.h"
#include "abi/native/services.h"
#include "console.h"
#include "kernel/startup/desktop.h"
#include "kernel/task/process.h"
#include "kernel/task/signals.h"

static void dispatch(struct process *p)
{
    int result = native_service_call(p);
    if (result == BLOCKED) {
        p->state = WAIT_IO;
        return;
    }
    p->deadline_set = false;
    if (result != RESUMED && p->state != WAIT_CHILD)
        p->space.frame.eax = result;
    if (p->state == WAIT_IO)
        p->state = RUNNABLE;
}

void schedule_session(struct process *initial, const char *desktop_app)
{
    unsigned slot = 0;
    while (initial->state != ZOMBIE) {
        if (desktop_running()) {
            int result = desktop_step(desktop_app);
            if (result) {
                if (!desktop_has_owner()) {
                    if (result < 0)
                        print("Desktop stopped unexpectedly\r\n");
                    return;
                }
                stop_desktop(result);
            }
        }
        task_refresh_time();
        bool waiting = false;
        for (unsigned i = 0; i < TASKS; ++i) {
            struct process *p = task_at(i);
            if (p->state == WAIT_IO || p->state == WAIT_CHILD) {
                unsigned number = pending_signal(p);
                if (number) {
                    struct native_frame *frame = &p->space.frame;
                    if (!(p->actions[number].flags & SA_RESTART) || !linux_i386_restart(p))
                        frame->eax = -EINTR;
                    p->state = RUNNABLE;
                    p->deadline_set = false;
                }
            }
            if (p->state == WAIT_IO) {
                dispatch(p);
                waiting |= p->state == WAIT_IO;
            }
        }
        unsigned scan = 0;
        while (scan < TASKS && task_at(slot)->state != RUNNABLE) {
            slot = (slot + 1) % TASKS;
            ++scan;
        }
        if (scan == TASKS) {
            if (waiting)
                continue;
            break;
        }
        struct process *p = task_at(slot);
        unsigned signal = pending_signal(p);
        if (signal) {
            deliver_signal(p, signal);
            if (p->state != RUNNABLE) {
                slot = (slot + 1) % TASKS;
                continue;
            }
        }
        unsigned status;
        uint32_t started = native_millis();
        uint32_t event = native_step(&p->space);
        task_charge(p, started);
        if (event == NATIVE_TIMER) {
            slot = (slot + 1) % TASKS;
            continue;
        }
        if (event != NATIVE_TRAP) {
            if (!slot) {
                print("Native program fault ");
                number(event & 0xff);
                print("\r\n");
            }
            finish_task(p, 11);
        } else if (linux_i386_exit(&p->space.frame, &status)) {
            if (!slot) {
                print("Native exit ");
                number(status);
                print("\r\n");
            }
            finish_task(p, status << 8);
        } else {
            dispatch(p);
        }
        slot = (slot + 1) % TASKS;
    }
}
