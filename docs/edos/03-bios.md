# 3. BIOS boot and FAT12

Run `python boot.py` after a distribution build. The firmware boots `build/ddos.img` as a 1.44 MiB floppy. The sector begins at physical address `0x7c00`. It normalizes the segment registers, sets a stack, remembers the boot drive and reads the kernel from reserved sectors.

## Check the size budget

The BIOS parameter block describes 2,880 sectors of 512 bytes. Of 241 reserved sectors, one contains the loader. That leaves 240 × 512 = 122,880 bytes for the flat kernel. Inspect your own output on the host.

```python
from pathlib import Path
from struct import unpack_from

boot = Path("build/ddos.img").read_bytes()[:512]
sector = unpack_from("<H", boot, 11)[0]
reserved = unpack_from("<H", boot, 14)[0]
budget = (reserved - 1) * sector
used = Path("build/kernel.bin").stat().st_size
assert used <= budget
print(budget - used, "bytes free")
```

The loader converts sector positions to floppy cylinder, head and sector coordinates, establishes a GDT and enters 32-bit code. The BIOS platform bridge can return temporarily to real mode for firmware calls.

## Separate the boot medium from userland

The FAT12 reader handles `A:/`. Kernel bytes precede the file area, so a directory listing cannot tell you the kernel size. If the prompt appears but `RUN` fails, check the separate ext2 system image on `B:/`. A successful boot has already exercised the reserved-sector reader.

## Source files

[`src/boot/bios/sector.asm`](../../src/boot/bios/sector.asm) · [`src/boot/bios/platform.asm`](../../src/boot/bios/platform.asm) · [`src/arch/x86/protected.asm`](../../src/arch/x86/protected.asm) · [`src/fs/fat12.c`](../../src/fs/fat12.c)

---

[← Building and linking the kernel](02-kernel-build.md) · [EDOS chapters](README.md) · [UEFI and the graphics handoff →](04-uefi.md)
