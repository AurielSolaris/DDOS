# 9. Scheduling, timers and waits

`schedule_session` runs until the initial task becomes a zombie or no useful work remains. It steps the desktop, refreshes time, checks pending signals and retries tasks waiting for I/O. It then scans for the next runnable slot.

## Interpret the state

| State | What allows progress |
| --- | --- |
| `RUNNABLE` | The next scheduler selection |
| `WAIT_IO` | A retry succeeds, a deadline expires or a signal interrupts |
| `WAIT_CHILD` | A matching exit or interruption |
| `WAIT_DESKTOP` | Desktop teardown restores its owner |
| `ZOMBIE` | Status collection or session cleanup |

A service returning `BLOCKED` leaves the saved call in place. A `RESUMED` result means another path has arranged the continuation. Writing an ordinary return value over the saved registers in either case would corrupt the retry or continuation.

## Trace a timeout

The first finite wait records `task_now() + millis`. Later retries compare against the same deadline. Restarting a fresh timeout on every retry could prevent it from ever expiring. Negative waits have no deadline.

The PIT preempts user code roughly every 10 ms. Long synchronous kernel operations can still delay other work. Compare `PING -c3 -i 0.5 10.0.2.2` with its reported round-trip times. The interval schedules requests. It is separate from the time spent waiting for each reply.

## Source files

[`edos/kernel/task/scheduler.c`](../../edos/kernel/task/scheduler.c) · [`edos/kernel/task/deadline.c`](../../edos/kernel/task/deadline.c) · [`src/arch/x86/native_clock.c`](../../src/arch/x86/native_clock.c) · [`edos/kernel/task/process.c`](../../edos/kernel/task/process.c)

---

[← Sessions, processes and descriptors](08-sessions.md) · [EDOS chapters](README.md) · [Signal delivery and interrupted calls →](10-signals.md)
