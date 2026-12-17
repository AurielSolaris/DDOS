# 3. Packaging the system and data images

The distribution separates replaceable system programs from persistent data. `build.py` writes the system image afresh and creates the data disk only when missing.

| Artifact | Consumer |
| --- | --- |
| `build/ddos.img` | BIOS boot medium and embedded UEFI boot disk |
| `build/uefi/EFI/BOOT/BOOTX64.EFI` | x64 firmware |
| `build/system.ext2` | Read-only guest `B:/` |
| `build/data-32g.qcow2` | Default persistent `D:/` |

## Package an extra file

```sh
python build.py --lua --file tools/tests/stress.lua --system-image build/lab.ext2
python boot.py --system-image build/lab.ext2
```

At the prompt check `DIR B:/bin` for `stress.lua`. The builder uses the basename and rejects duplicates, non-ASCII names and names over 80 characters. `--file` adds bytes to the system disk. It does not compile source. Use `--app` for a C demo or `--lua` for an interpreter.

`SystemImage` constructs directory entries and file blocks, then replaces the destination through a temporary file. The system disk is 8 MiB. If a large extra file exhausts space, reduce the packaged content. Increasing `--data-gib` affects a different disk.

The launcher copies `B:` for the VM and attaches `D:` persistently. A new system build therefore cannot reset a document you saved on the data disk.

## Source files

[`tools/system_image.py`](../../tools/system_image.py) · [`tools/disk_image.py`](../../tools/disk_image.py) · [`tools/mkext2.py`](../../tools/mkext2.py) · [`build.py`](../../build.py)

---

[← Boot modes and QEMU](02-boot.md) · [DDOS chapters](README.md) · [The DDOS command shell →](04-shell.md)
