# 5. Privilege domains and trap entry

At the DDOS prompt run `RINGS`. This exercises the transition machinery without granting a disk tool permission to write. Try it under both firmware modes when changing descriptor setup.

| Ring | Typical execution | Access |
| --- | --- | --- |
| 0 | Kernel, drivers, built-in shell | Kernel state and device I/O |
| 1 | Authorized disk job | One selected disk through checked services |
| 2 | Normal applications, including the doas client | Task mappings and services |

## Follow an interrupt

`prepare_descriptors` builds the segment and interrupt descriptors. `native_step` selects the current task's mapping and privilege level. An `INT 80h` enters through a DPL-2 gate using the dedicated kernel entry stack. The saved register layout is shared with assembly. A static assertion checks the 60-byte native frame.

Ring 1 and Ring 2 execute with bounded segments, ordinary kernel memory unmapped and IOPL zero. Write protection also covers the transition page. The diagnostic grants temporary port `0x80` access to its Ring 1 probe. That exception is confined to the test.

## Debug a fault

Record the vector printed after `Native program fault`. A vector 14 indicates a page fault. Check the task stack size, mapping and buffer bounds. A service that detects a bad user address can instead return `-EFAULT` to a still-running program. The distinction tells you whether the failure happened during instruction execution or checked argument handling.

## Source files

[`src/arch/x86/domains.c`](../../src/arch/x86/domains.c) · [`src/arch/x86/domain_entry.asm`](../../src/arch/x86/domain_entry.asm) · [`src/include/x86_domains.h`](../../src/include/x86_domains.h) · [`src/include/native.h`](../../src/include/native.h)

---

[← UEFI and the graphics handoff](04-uefi.md) · [EDOS chapters](README.md) · [ELF loading and interpreter scripts →](06-images.md)
