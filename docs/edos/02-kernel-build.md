# 2. Building and linking the kernel

Run the kernel build from the repository root. It needs Python, NASM, Clang, LLD and LLVM object tools.

```sh
python -m tools.build_edos
llvm-readelf -S build/kernel.elf
llvm-readelf -S build/uefi-kernel.elf
```

The kernel build regenerates both firmware artifacts. Use `python build.py` for the system disk and native programs. A previous `build/system.ext2` can still contain older programs after a kernel-only change.

## How a component reaches both images

`build_kernel_components` assembles the protected-mode entry objects and compiles the C components for freestanding i386. The build prefixes allocated sections of native runtime objects with `.edos.extended.runtime`. Selected driver sections receive individual names. The linker script collects these into the correct memory regions. Adding a file to the source tree alone has no effect.

| Linker check | What to inspect |
| --- | --- |
| Bridge and state exceed one page | Entry assembly, GDT and interrupt metadata |
| BSS ends above `0xd000` | New static buffers or unexpectedly low sections |
| Extended code passes `0x1e000` | Runtime text and read-only tables |
| Workspace too large | Filesystem and USB buffers at `0x3c000` and `0x40000` |

Compare `build/kernel.map` and `build/uefi-kernel.map`. Find the object and its input section before changing the layout. The UEFI handoff starts exactly where extended code must end. Moving that boundary also changes the loader's contract.

## Source files

[`tools/build_edos.py`](../../tools/build_edos.py) · [`tools/build_common.py`](../../tools/build_common.py) · [`src/arch/x86/kernel.ld`](../../src/arch/x86/kernel.ld) · [`src/boot/uefi/payload.asm`](../../src/boot/uefi/payload.asm)

---

[← What runs in EDOS](01-overview.md) · [EDOS chapters](README.md) · [BIOS boot and FAT12 →](03-bios.md)
