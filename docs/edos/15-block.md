# 15. Block devices and ATA PIO

Run `DISKS` at the DDOS prompt. Match the reported capacities to your QEMU attachments before debugging filesystem code.

| Physical index | Backend | Typical use |
| --- | --- | --- |
| 0 | ATA primary slave | Persistent `D:/` |
| 1 | ATA secondary master | Read-only `B:/` |
| 2 | USB mass storage | Optional `E:/` |

## A two-sector read

The ext2 superblock starts at byte 1024. With 512-byte logical sectors, EDOS requests LBA 2 and a count of two. `block_read` checks the callback, batch size and bounds. It uses `count > sectors - lba` after checking the starting LBA, avoiding overflow from adding two unchecked values.

The ATA backend advertises a batch of one sector. The common layer therefore makes two calls and advances the buffer by 512 bytes between them. The driver selects the correct command and alternate ports, waits for readiness and moves data words through the PIO port.

## Writes and durability

A write callback and a flush callback serve different purposes. ext2 relies on both for metadata ordering. The VFS also checks whether a drive is mounted before granting raw writes. A device can remain fully readable while refusing raw modification.

When a read fails at the last sector, compare the advertised sector count against the requested **exclusive** end. The last address is one less than the count.

## Source files

[`src/include/block.h`](../../src/include/block.h) · [`src/drivers/block.c`](../../src/drivers/block.c) · [`src/drivers/ata.c`](../../src/drivers/ata.c) · [`src/fs/vfs.c`](../../src/fs/vfs.c)

---

[← Volumes, path resolution and FAT12](14-vfs.md) · [EDOS chapters](README.md) · [Ext2 lookup and mutation →](16-ext2.md)
