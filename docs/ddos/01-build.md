# 1. Build your first distribution

Run host commands from the repository root. The kernel and SDK require Python 3, NASM, Clang, LLD and LLVM object tools. QEMU runs the VM. Its `qemu-img` utility creates QCOW2 disks. For a full port build add a POSIX shell, Git, Make, a C compiler with a 32-bit runtime, Autotools, curl, patch, tar and ncurses tools. See the [host setup notes](../../README.md#build-and-run).

```sh
python build.py --all --no-wifi
python boot.py
```

At the DDOS prompt run `VER`, `DISKS` and `DIR B:/bin`. A full build includes Lua, runit, BusyBox, the desktop, disk tools, DOS VM and htop. Ordinary networking works with the Wi-Fi bridge disabled.

## Choose a smaller build

```sh
python build.py --runit --lua --htop --system-image build/console.ext2
python boot.py --system-image build/console.ext2 --runit
```

Bare port flags select a subset. Runit pulls in BusyBox, Lua brings luac, and cfdisk brings auto-part. A plain build auto-discovers existing complete outputs. Missing required ports invoke their build scripts and can fetch upstream sources. The builder reuses cached binaries. When editing a port, rerun its recipe before packaging.

Use `--all --wifi current` for [the connected host profile](10-wifi.md). To keep the full system disk while experimenting, give each build its own `--system-image` path. Firmware artifacts are still shared.

## Build MiniSkia separately

Use `python tools/build_miniskia.py` for just the freestanding i386 archive
and its license bundle. Clang and llvm-ar suffice. The opt-in
`python build.py --miniskia` also builds the normal distribution. The
archive stays outside the system image and is independent of port selection.
See the [renderer guide](../../ddos/graphics/miniskia/README.md) for a C
example and [host and guest tests](24-testing.md#miniskia-in-edos).

## Source files

[`build.py`](../../build.py) · [`tools/build_features.py`](../../tools/build_features.py) · [`tools/build_common.py`](../../tools/build_common.py) · [`tools/setup-references.sh`](../../tools/setup-references.sh)

---

[DDOS chapters](README.md) · [Boot modes and QEMU →](02-boot.md)
