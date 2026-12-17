# 2. Boot modes and QEMU

The build emits both firmware targets. Pick one launch command at a time. The modes below assume the programs from a full build are present.

| Host command | First interaction |
| --- | --- |
| `python boot.py` | BIOS console. Enter `RUN` to test the SDK demo. |
| `python boot.py --uefi` | GOP console. Enter `NANOWM` for the desktop. |
| `python boot.py --runit` | UEFI and PID 1. Type `desktop` in BusyBox. |
| `python boot.py --calculator` | UEFI with the calculator startup option. |

## Capture a boot

```sh
python boot.py --uefi --ram-mib 512 --vram-mib 64 --debug-log build/guide-boot.log
```

Run `MEM` and `RINGS`. After shutdown inspect the host log. Guest RAM and display memory are separate settings. The native arena remains a fixed reservation. A large machine RAM value cannot increase a compact program's stack.

The launcher searches for QEMU, then finds matching x64 firmware and a variables template for UEFI. It copies the latter and the EFI directory into a temporary workspace. The system image is also copied, so an already running guest keeps its version after a rebuild.

If startup fails before the first guest line, check the emulator path, selected firmware and image paths. If the DDOS prompt works but an app is absent, inspect `B:/bin` and [packaging](03-images.md).

## Source files

[`boot.py`](../../boot.py) · [`tools/host.py`](../../tools/host.py) · [`src/kernel/shell.c`](../../src/kernel/shell.c) · [`src/boot/uefi/platform.c`](../../src/boot/uefi/platform.c)

---

[← Build your first distribution](01-build.md) · [DDOS chapters](README.md) · [Packaging the system and data images →](03-images.md)
