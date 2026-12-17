# 5. Persistent disks and USB

Use separate image paths for experiments. The following commands select a new 1 GiB sparse raw disk instead of the default QCOW2 disk. Choose unused names or keep the existing contents if these files already exist.

```sh
python build.py --data-image build/guide-data.ext2 --data-gib 1 --data-format raw
python boot.py --data-image build/guide-data.ext2
```

At the guest prompt create a file on `D:/` and enter `SHUTDOWN`. Repeat the boot command and use `TYPE` to check that the file survived. A raw image's logical length can exceed the bytes actually allocated on the host.

## Attach a USB image

After shutting down, create the small sample volume and attach it as an EHCI disk.

```sh
python -c "from pathlib import Path; from tools.mkext2 import create_if_missing; create_if_missing(Path('build/guide-usb.ext2'))"
python boot.py --uefi --data-image build/guide-data.ext2 --usb-image build/guide-usb.ext2
```

Run `DISKS`, then `DIR E:/`. Try `WRITE E:/check.txt guest` followed by `TYPE E:/check.txt`. This writes to the attached image, so use a disposable one.

The filesystem must begin at sector zero. DDOS does not scan a partition table for a mountable ext2 partition. A detected device can therefore lack a drive letter. See [USB enumeration](../edos/17-usb.md) and [writable layouts](../edos/16-ext2.md).

## Source files

[`tools/disk_image.py`](../../tools/disk_image.py) · [`tools/mkext2.py`](../../tools/mkext2.py) · [`boot.py`](../../boot.py) · [`src/drivers/usb-storage.c`](../../src/drivers/usb-storage.c)

---

[← The DDOS command shell](04-shell.md) · [DDOS chapters](README.md) · [Write a native C program →](06-sdk.md)
