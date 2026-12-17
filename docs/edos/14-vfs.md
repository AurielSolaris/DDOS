# 14. Volumes, path resolution and FAT12

Drive letters, ATA units and physical disk numbers are separate namespaces. Start with `vfs_resolve` for path selection and `vfs_select` for the actual mount.

| Path | Native interpretation |
| --- | --- |
| `/bin/lua` | `B:/bin/lua` |
| `/D:/notes` | Explicit data volume after POSIX prefix handling |
| `notes` | Calling task's current directory |
| `/dev/tty` | Virtual console node |
| `/tmp/item` | Session RAM file |
| `B:/tmp/item` | A path within the system ext2 image |

The linked shell also tracks directories per drive. It calls the resolver with DOS-style interpretation. DOS programs have their own file adapter with case folding. Check which caller created the path before reproducing a lookup failure.

## Mount order

`vfs_mount` probes the FAT12 boot medium, ATA units zero and one, then optional USB storage. It removes the system disk's write callback before mounting. The ext2 implementation maintains a selected volume, so callers must select the correct volume around operations.

FAT12 expects 512-byte sectors, one sector per cluster, two nine-sector FATs and 224 root entries. It derives the root location from the reserved count. An unreadable `A:/` can therefore be a geometry mismatch even when the boot sector executed successfully.

The session has room for one 256-byte temporary file. Use `D:/` for persistent files.

## Source files

[`src/fs/vfs.c`](../../src/fs/vfs.c) · [`src/include/vfs.h`](../../src/include/vfs.h) · [`src/fs/fat12.c`](../../src/fs/fat12.c) · [`edos/kernel/io/devices.c`](../../edos/kernel/io/devices.c)

---

[← Pipes and local sockets](13-ipc.md) · [EDOS chapters](README.md) · [Block devices and ATA PIO →](15-block.md)
