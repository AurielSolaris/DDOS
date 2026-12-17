# 10. Signal delivery and interrupted calls

Use the `SIGUSR1` portion of [native_runtime.c](../../tools/tests/native_runtime.c) as the smallest end-to-end example. The program registers a handler, signals itself and checks the number observed by the handler.

## From sender to handler

`signal_send` selects a PID or group and sets a pending bit. Repeated instances can coalesce. Signal zero checks for a matching task without scheduling delivery. Stopped tasks are unsupported and `SIGSTOP` is rejected.

`pending_signal` considers the mask, prioritizes `SIGKILL` and avoids nesting ordinary handlers. Delivery clears the bit. A default fatal action ends the task. A user handler needs a writable stack span for the restorer and signal number. EDOS saves the interrupted registers, FPU state and mask, updates ESP and redirects EIP.

`signal_return` restores those saved values and returns `RESUMED`. Calling it outside a handler returns `EINVAL`.

## Restart or interrupt

For a waiting task, `SA_RESTART` permits a retry only for the supported read, write, child wait and gather-write operations. `NtRestartService` also verifies that the preceding instruction really was `INT 80h` before rewinding EIP by two bytes. Otherwise the call returns `EINTR`.

A foreground program can also interpret a console byte itself. Lua ping checks for Ctrl-C and Esc through its console wait binding. That path does not require a Unix terminal process-group implementation.

## Source files

[`edos/kernel/task/signals.c`](../../edos/kernel/task/signals.c) · [`edos/kernel/task/scheduler.c`](../../edos/kernel/task/scheduler.c) · [`edos/abi/native/dispatch.c`](../../edos/abi/native/dispatch.c)

---

[← Scheduling, timers and waits](09-scheduling.md) · [EDOS chapters](README.md) · [Native services and Linux compatibility →](11-services.md)
