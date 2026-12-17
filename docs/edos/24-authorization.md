# 24. Disk authorization and doas

The authorization question is narrow. May this job modify this specific unmounted device? EDOS bases that decision on how the client was launched, the requested command and the device state.

## Follow the grant

1. The local shell's `DOAS` branch starts the trusted client with a one-use console role. Starting that file through a normal shell leaves `may_doas` clear.
2. `doas_exec` clears the flag before copying arguments. A malformed request consumes the opportunity as well.
3. The kernel maps the command to a specific program on `B:/bin` and resolves the device to a physical node.
4. `vfs_disk_writable` requires write and flush callbacks and an unmounted disk. The system disk lacks its write callback.
5. After successful image replacement the task records the granted node. Native disk jobs enter Ring 1. The DOS adapter checks the grant again for emulated disk operations.

The native dispatcher denies fork and further image replacement to granted jobs. Opening a physical device for writing also checks the node against the grant.

## Verify without writing

Use `DISKS` to identify the system and mounted data volumes. From BusyBox invoke `/bin/doas` without arguments to see its usage. That invocation cannot acquire the console role. See [disk administration](../ddos/15-disks.md) before testing with any writable image.

## Source files

[`edos/kernel/security/doas.c`](../../edos/kernel/security/doas.c) · [`edos/kernel/task/session.c`](../../edos/kernel/task/session.c) · [`edos/kernel/io/files.c`](../../edos/kernel/io/files.c) · [`src/fs/vfs.c`](../../src/fs/vfs.c)

---

[← Desktop startup and ownership](23-desktop.md) · [EDOS chapters](README.md) · [DOS loader and interrupt adapter →](25-dos.md)
