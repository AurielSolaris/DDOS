# 8. Sessions, processes and descriptors

Compare two invocations of `RUN` with two commands issued from the same BusyBox session. The first pair creates separate native sessions. BusyBox and its children share a running session.

## Session startup

`native_session` obtains reserved memory, clears the session storage and binds the task table, file table, IPC, console and desktop state. It initializes slot zero, attaches standard handles and executes the requested path. Init starts with PID 1. Ordinary console launches start with PID 2. A task slot is an array index and can later hold another PID.

## Fork and reap

1. `fork_task` rejects an image larger than an ordinary task slot and checks for a free slot.
2. It copies the process and user image, assigns a new PID and sets the child's saved EAX to zero. Open file references point to shared file objects.
3. The child can replace its image. Descriptors marked close-on-exec are closed during successful replacement.
4. `finish_task` releases descriptors and records status. A waiting parent can collect the zombie through `wait_child`.

The session supports 24 task slots. A table full of unreaped children can cause `EAGAIN` even when little computation is happening. Inspect child statuses and waits before changing capacity.

[The runtime regression](../../tools/tests/native_runtime.c) checks a subtle case. A child reads one byte from an inherited handle. The parent then sees the following byte because both handles share the offset.

## Source files

[`edos/kernel/task/session.c`](../../edos/kernel/task/session.c) · [`edos/kernel/task/session_storage.h`](../../edos/kernel/task/session_storage.h) · [`edos/kernel/task/process.c`](../../edos/kernel/task/process.c) · [`edos/kernel/task/context.h`](../../edos/kernel/task/context.h)

---

[← Task memory, heap and mappings](07-memory.md) · [EDOS chapters](README.md) · [Scheduling, timers and waits →](09-scheduling.md)
