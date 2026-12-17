# 15. Disk inspection and authorization

Build with `python build.py --cfdisk`. Use the read-only view first in the guest.

```text
CFDISK -r \\.\PhysicalDrive0
```

| PhysicalDrive number | Compatibility name | Typical filesystem |
| --- | --- | --- |
| 0 | `/dev/sda` | ATA data disk D: |
| 1 | `/dev/sdb` | ATA system disk B: |
| 2 | `/dev/sdc` | USB disk E: when mounted |

A filesystem can occupy the entire device. An empty partition listing alone says nothing about whether the device contains files. Exit without writing. Use disposable images for partition experiments.

## What a write requires

`DOAS` asks for console confirmation and gives the approved operation a limited grant. Mounted-device checks still apply. See [EDOS authorization](../edos/24-authorization.md).

`auto-part` opens a physical target for exclusive read/write access. It checks for signatures and partition data and requires zeroed leading 34 and trailing 33 sectors. Even those checks cannot prove that the middle is unused. On success it creates one aligned GPT data partition. Formatting and mounting would be separate operations. DDOS currently expects whole-device filesystems for its standard drive letters.

## Source files

[`ddos/programs/auto_part.c`](../../ddos/programs/auto_part.c) · [`ddos/programs/doas.c`](../../ddos/programs/doas.c) · [`ddos/ports/cfdisk/build.sh`](../../ddos/ports/cfdisk/build.sh) · [`edos/kernel/security/doas.c`](../../edos/kernel/security/doas.c)

---

[← DOS binaries and DOSVM](14-dos.md) · [DDOS chapters](README.md) · [Nano-X and NanoWM startup →](16-desktop.md)
