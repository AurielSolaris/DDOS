# 12. Handles and device I/O

Each task has 16 descriptor slots. A nonzero entry identifies a session file object by its index plus one. The session has 64 file objects. This distinction explains why two descriptors can share a position while retaining different close-on-exec settings.

## Walk a read

1. `fd` checks the descriptor number and translates the stored index.
2. `io_read` checks access mode and obtains a writable span in the caller.
3. The volume selects a pipe queue, TCP connection, device, temporary file or filesystem path.
4. The backing operation returns a count, error or scheduler result. A short successful read is legal.

Reading `/dev/null` yields EOF. `/dev/zero` fills the requested span. A console read can block if a key has not arrived. Mouse reads need room for a complete three-byte report. Inspect `device_ioctl` for console, framebuffer and disk request layouts.

## Closing the last reference

`close_fd` clears the task slot and its close-on-exec bit. Only the final reference invokes endpoint cleanup. If a pipe reader never sees EOF, look for a second writer inherited across fork. Check both process descriptors and shared references before changing the pipe code.

[The SDK guide](../ddos/06-sdk.md) demonstrates checked output through this path.

## Source files

[`edos/kernel/io/files.c`](../../edos/kernel/io/files.c) · [`edos/kernel/io/files.h`](../../edos/kernel/io/files.h) · [`edos/kernel/io/files_state.h`](../../edos/kernel/io/files_state.h) · [`edos/kernel/io/devices.c`](../../edos/kernel/io/devices.c)

---

[← Native services and Linux compatibility](11-services.md) · [EDOS chapters](README.md) · [Pipes and local sockets →](13-ipc.md)
