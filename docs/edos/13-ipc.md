# 13. Pipes and local sockets

A local connection uses a pair of input queues. Each holds 4 KiB and tracks a start offset and byte count. A write to one endpoint fills its peer's input queue. Sixteen pipe pairs are available in a session.

## Connect by name

The named-pipe adapter accepts names such as `\\.\pipe\desktop`. The key can contain up to 31 ASCII letters, digits, hyphens or underscores. Names are folded to lowercase. A server opens with `O_CREAT | O_EXCL | O_RDWR`. A client opens with `O_RDWR`. An existing server name yields `EEXIST` on a second creation. A missing server yields `ENOENT` on connection.

The local socket adapter instead exposes the `AF_UNIX` stream sequence. A server binds, listens and accepts. On connect, EDOS allocates a pipe and queues the server end for acceptance. The connected client file becomes a pipe endpoint. A full backlog returns `EAGAIN`.

## Diagnose an empty queue

| Condition | Result |
| --- | --- |
| Peer still open, blocking read | Wait |
| Peer still open, nonblocking read | `EAGAIN` |
| Peer closed after connection, bytes remain | Drain queued bytes |
| Peer closed after connection, queue empty | EOF |

Nano-X uses `/tmp/.nano-X` as a listener name. A directory listing of `/tmp` cannot establish listener readiness. [Desktop startup](23-desktop.md) inspects the server's open files.

## Source files

[`edos/kernel/io/local.c`](../../edos/kernel/io/local.c) · [`edos/kernel/io/local_state.h`](../../edos/kernel/io/local_state.h) · [`edos/kernel/io/local.h`](../../edos/kernel/io/local.h)

---

[← Handles and device I/O](12-handles.md) · [EDOS chapters](README.md) · [Volumes, path resolution and FAT12 →](14-vfs.md)
