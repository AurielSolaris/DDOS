# 4. UEFI and the graphics handoff

Use `python boot.py --uefi` with x64 OVMF installed. The launcher creates a temporary EFI directory and variable store. Firmware loads `EFI/BOOT/BOOTX64.EFI`, a 64-bit application containing the 32-bit kernel payload and boot disk image.

## Read the handoff

`efi_main` reserves contiguous pages below 2 GiB. Pointers expressed as offsets in the handoff are relative to the allocation base.

| Location or field | Meaning |
| --- | --- |
| Offset 0 | Kernel entry and image |
| `0x1e000` | `struct uefi_handoff` |
| `0x41000` | Embedded boot disk |
| `domain_arena` | Page-aligned area beyond the disk |
| `stride` | Pixels per scanline, including padding |

The GOP selector prefers a suitable mode at or above 1280×720. The loader may allocate a separate shadow surface when its byte count fits the mapping limit and is page-aligned. Direct presentation remains possible without that allocation.

## Why startup can fail

After allocation, the loader reads the memory map and passes its key to `ExitBootServices`. A stale key causes another map read, with up to three attempts. Once firmware services have exited, assembly leaves long mode and enters the 32-bit kernel.

An allocation error points to contiguous memory availability. A GOP error points to the display mode or format. If text works but desktop startup fails, inspect [framebuffer access](22-graphics.md) and the system disk next.

## Source files

[`src/boot/uefi/loader.c`](../../src/boot/uefi/loader.c) · [`src/boot/uefi/entry.asm`](../../src/boot/uefi/entry.asm) · [`src/boot/uefi/uefi_handoff.h`](../../src/boot/uefi/uefi_handoff.h) · [`src/boot/uefi/platform.c`](../../src/boot/uefi/platform.c)

---

[← BIOS boot and FAT12](03-bios.md) · [EDOS chapters](README.md) · [Privilege domains and trap entry →](05-domains.md)
