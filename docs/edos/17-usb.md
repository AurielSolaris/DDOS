# 17. EHCI and USB mass storage

Attach a raw image before boot. The supported path uses one directly connected high-speed USB 2.0 mass-storage device. Hubs and hotplug are outside this driver.

## Follow enumeration

1. The EHCI driver locates the controller on PCI bus zero, initializes queues and resets a port.
2. Control transfers read descriptors and assign the device address. The storage driver looks for a SCSI transparent interface with Bulk-Only Transport and bulk endpoints in both directions.
3. `READ CAPACITY` reports the last logical block and block size. EDOS requires 512-byte blocks and converts the last block number to a count.
4. The VFS attempts ext2 from the start of the device. A partitioned image can pass enumeration and still have no `E:/` mount.

## Transfer limits

The driver reserves an aligned page for descriptors, setup bytes and a 3,584-byte bounce buffer. That buffer holds seven sectors. The block layer splits larger transfers. Bulk transport associates commands with tags. Recovery resets the interface, clears endpoint halts and resets data toggles.

Use the [USB exercise](../ddos/05-storage.md) with a disposable image. If `DISKS` lists a device but `DIR E:/` fails, inspect image format and filesystem offset before changing the controller code. If the device never appears, inspect controller configuration, endpoint discovery and capacity checks first.

## Source files

[`src/drivers/ehci.c`](../../src/drivers/ehci.c) · [`src/drivers/usb-storage.c`](../../src/drivers/usb-storage.c) · [`src/include/ehci.h`](../../src/include/ehci.h) · [`src/include/block.h`](../../src/include/block.h)

---

[← Ext2 lookup and mutation](16-ext2.md) · [EDOS chapters](README.md) · [Console, keyboard and mouse →](18-console.md)
