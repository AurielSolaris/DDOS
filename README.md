# DDOS

DDOS (DOS Derived OS) is a 32-bit x86 operating system based on the
published MS-DOS 4.0 source. **EDOS (Extend DOS Kernel)** is its
modular monolithic kernel, written in C and NASM. **DDOS** assembles
EDOS with the shell, SDK, init, desktop, bundled tools, and the system
image. It boots through BIOS or x64 UEFI and runs DOS COM and MZ programs
in a protected emulator.

## Quick start

From the repository root, build the full distribution, then choose one
boot command. A fresh checkout needs the [host tools](#build-and-run)
and [port dependencies](#busybox-runit-and-nano-x).

```sh
python build.py --all --wifi current
python boot.py --uefi
```

Use `--all --no-wifi` on hosts without Linux NetworkManager. QEMU still
uses the host internet connection. For an interactive choice, use
`python build.py --all`. Rebuilding preserves the persistent data image.

| Boot command | Starting environment |
| --- | --- |
| `python boot.py` | BIOS and the DDOS prompt |
| `python boot.py --uefi` | UEFI and the DDOS prompt. Enter `NANOWM` for the desktop. |
| `python boot.py --runit` | UEFI with runit as PID 1. Enter `desktop` in BusyBox. |
| `python boot.py --calculator` | UEFI directly into Calculator |

At the DDOS prompt try `PING -c 3 10.0.2.2`, `PING6 -c 1 fec0::2`,
`HTTP example.com` or `LUA -e "print(6 * 7)"`. Use `HELP` for shell commands.

[All chapters](#documentation-and-chapters) ·
[Build features](#choosing-build-features) · [MiniSkia](#miniskia) · [Networking](#networking-in-qemu) ·
[Ping options](#lua-ping-and-ping6) · [Wi-Fi](#wi-fi-in-qemu) ·
[Lua](#lua) · [Syscall map](docs/edos/11-services.md#syscall-map) ·
[Directory structure](#directory-structure) · [Tests](#qemu-smoke-checks)

## Documentation and chapters

Start at the [documentation home](docs/README.md) or open the [syscall map](docs/edos/11-services.md#syscall-map).
The left column follows the kernel from startup to interrupt handling. The right column covers the distribution and its programs.

| [EDOS kernel guide](docs/edos/README.md) | [DDOS operating system guide](docs/ddos/README.md) |
| --- | --- |
| [01. What runs in EDOS](docs/edos/01-overview.md) | [01. Build your first distribution](docs/ddos/01-build.md) |
| [02. Building and linking the kernel](docs/edos/02-kernel-build.md) | [02. Boot modes and QEMU](docs/ddos/02-boot.md) |
| [03. BIOS boot and FAT12](docs/edos/03-bios.md) | [03. Packaging the system and data images](docs/ddos/03-images.md) |
| [04. UEFI and the graphics handoff](docs/edos/04-uefi.md) | [04. The DDOS command shell](docs/ddos/04-shell.md) |
| [05. Privilege domains and trap entry](docs/edos/05-domains.md) | [05. Persistent disks and USB](docs/ddos/05-storage.md) |
| [06. ELF loading and interpreter scripts](docs/edos/06-images.md) | [06. Write a native C program](docs/ddos/06-sdk.md) |
| [07. Task memory, heap and mappings](docs/edos/07-memory.md) | [07. Musl and the port build system](docs/ddos/07-ports.md) |
| [08. Sessions, processes and descriptors](docs/edos/08-sessions.md) | [08. BusyBox and runit startup](docs/ddos/08-runit.md) |
| [09. Scheduling, timers and waits](docs/edos/09-scheduling.md) | [09. Testing the network in layers](docs/ddos/09-network.md) |
| [10. Signal delivery and interrupted calls](docs/edos/10-signals.md) | [10. Host Wi-Fi integration](docs/ddos/10-wifi.md) |
| [11. Native services and Linux compatibility](docs/edos/11-services.md) | [11. Lua and bytecode](docs/ddos/11-lua.md) |
| [12. Handles and device I/O](docs/edos/12-handles.md) | [12. Lua ping and ping6](docs/ddos/12-ping.md) |
| [13. Pipes and local sockets](docs/edos/13-ipc.md) | [13. HTTP and the Winsock-style SDK](docs/ddos/13-http.md) |
| [14. Volumes, path resolution and FAT12](docs/edos/14-vfs.md) | [14. DOS binaries and DOSVM](docs/ddos/14-dos.md) |
| [15. Block devices and ATA PIO](docs/edos/15-block.md) | [15. Disk inspection and authorization](docs/ddos/15-disks.md) |
| [16. Ext2 lookup and mutation](docs/edos/16-ext2.md) | [16. Nano-X and NanoWM startup](docs/ddos/16-desktop.md) |
| [17. EHCI and USB mass storage](docs/edos/17-usb.md) | [17. From a draw call to the screen](docs/ddos/17-presentation.md) |
| [18. Console, keyboard and mouse](docs/edos/18-console.md) | [18. Launcher, shortcuts and input](docs/ddos/18-launcher.md) |
| [19. Ethernet, ARP and DNS](docs/edos/19-ethernet.md) | [19. Display settings and typography](docs/ddos/19-settings.md) |
| [20. ICMP and IPv6 neighbor discovery](docs/edos/20-echo.md) | [20. File Manager and Notepad](docs/ddos/20-files.md) |
| [21. TCP streams and the HTTP client](docs/edos/21-tcp.md) | [21. Calculator, Calendar, Clock and Snake](docs/ddos/21-apps.md) |
| [22. Framebuffer mapping and presentation](docs/edos/22-graphics.md) | [22. Task Manager and htop](docs/ddos/22-monitoring.md) |
| [23. Desktop startup and ownership](docs/edos/23-desktop.md) | [23. Wallpaper and glass panels](docs/ddos/23-wallpaper.md) |
| [24. Disk authorization and doas](docs/edos/24-authorization.md) | [24. Host and guest regression tests](docs/ddos/24-testing.md) |
| [25. DOS loader and interrupt adapter](docs/edos/25-dos.md) | [25. Ship and verify a new program](docs/ddos/25-packaging.md) |

## Project website

The [site directory](site/) contains the DDOS project website, built with
React, TanStack Router, SCSS, and a WebGL wallpaper with a CSS fallback.
It includes an interactive desktop preview with draggable app windows,
a keyboard-driven simulated terminal, and a QEMU build guide.

The [DDOS specification](https://dos-extend.vercel.app/#/docs) explains
the EDOS and DDOS source boundaries, firmware handoff, privilege model, DOS and native ABIs,
filesystems, drivers and IPC, runit, graphics, desktop apps, and build
artifacts. Each component page describes its execution flow, interfaces,
current limits, and source files.

| Capability | Current implementation |
| --- | --- |
| VM memory and storage | 4 GiB fixed guest RAM by default, with an 8 GiB preset and a 32 GiB persistent QCOW2 disk. Native tasks use a reserved low-memory arena. |
| Init | `python boot.py --runit` runs runit as PID 1. Type `desktop` in BusyBox to launch the UI, then press Esc to return to the same shell. |
| Network | Polled NE2000 Ethernet, IPv4 and IPv6 echo, Cloudflare DNS, IPv4 TCP and HTTP, optional host Wi-Fi bridge. |
| Lua | Static Lua 5.5.1, luac, an EDOS networking module and the Lua ping commands. |
| Desktop apps | Calculator, Calendar, Clock, Notepad, File Manager, Settings, Task Manager, and Snake. |
| UI | Nano-X and NanoWM with a searchable launcher, frosted panels, 75–125% app scaling, and CPU or SSE2 presentation. Inter desktop text and the JetBrains Mono UEFI console use grayscale antialiasing. |


```sh
cd site
bun install
bun run dev
```

Run `bun run build` to generate `site/dist/`. For Vercel, set the Root
Directory to `site`. See the [website README](site/README.md) for details.

## Build and run

Install Python 3, NASM, LLVM with Clang, ld.lld, lld-link, and llvm-objcopy, and
QEMU. The UEFI launch also needs EDK II or OVMF firmware. The build runs
natively on Linux and Windows. On Arch Linux, install the host tools with
`sudo pacman -S --needed base-devel clang lld llvm nasm python qemu-img qemu-system-x86 qemu-ui-gtk edk2-ovmf`.
The launcher detects Arch's installed x64 OVMF image and copies its variables
file for each VM. The default configuration gives QEMU **4 GiB of fixed RAM**
and attaches a **32 GiB persistent QCOW2 disk** for `D:/`. Select the 8 GiB
RAM preset with `--ram-gib 8`, or use `--ram-mib` for a fixed size from 64
through 8192 MiB. The 32-bit non-PAE kernel uses a reserved low-memory arena
for native tasks. It does not allocate across all configured guest RAM.
The emulator's separate Standard VGA memory defaults to 512 MiB and can be
set with `--vram-mib`.

```sh
python build.py
python boot.py          # BIOS with DOS COM and MZ EXE execution
python boot.py --uefi   # x64 UEFI with GOP graphics
```

### Choosing build features

```sh
python build.py --all
python build.py --all --wifi current
python build.py --all --no-wifi
python build.py --desktop --runit --lua --htop --wifi readonly
```

`--all` includes BusyBox, runit, the NanoWM desktop, cfdisk, auto-part,
Lua, luac, DOS VM and htop. It prompts for Wi-Fi and falls back to read-only
when standard input is closed. See [Wi-Fi in QEMU](#wi-fi-in-qemu) for overrides.
BIOS and UEFI images are always built. Choose the startup mode at boot.

Chain bare port switches to select a subset. `--runit` includes BusyBox,
`--lua` includes luac, and `--cfdisk` includes auto-part. Use `--dosvm`,
`--busybox`, `--auto-part`, `--luac` or `--microwindows` for individual ports.
Without bare port switches, existing outputs are discovered automatically.
`--desktop` requires the full Microwindows suite and works with either mode.
Explicit file or directory arguments override cached paths.

Missing ports use the existing shell build scripts. They can fetch pinned
sources and prepare the musl sysroot. See [build dependencies](#busybox-runit-and-nano-x).
Use `--wallpaper PATH` or `--file PATH` for your own assets.

| Build switch | Included programs or effect |
| --- | --- |
| `--busybox [FILE]` | BusyBox and its `sh` entry point |
| `--runit [DIR]` | runit, runit-init, runsvdir, runsv, sv and the required shell |
| `--desktop` or `--microwindows [DIR]` | Nano-X, NanoWM, the launcher and desktop apps |
| `--lua [FILE]` and `--luac [FILE]` | Interpreter and compiler. Bare `--lua` requests both. |
| `--cfdisk [FILE]` and `--auto-part [FILE]` | Disk tools. Bare `--cfdisk` requests both. |
| `--dosvm [FILE]` | COM and MZ emulator |
| `--htop [FILE]` | Process monitor |
| `--miniskia` | Build the optional i386 static renderer archive alongside the system images. |
| `--app PATH` | Replace the native demo source |
| `--file PATH` | Add a file to `B:/bin`. Repeat for multiple files. |
| `--wallpaper PATH` | Convert a desktop wallpaper using Pillow |
| `--system-image PATH` | Write an alternate system disk. Pass the same path to `boot.py`. |

The builder reuses existing binaries. To rebuild a changed port, rerun
its `tools/build-*.sh` recipe before packaging. The bundled Lua port is
rebuilt automatically when selected and its cached network bindings are
missing. `--all` does not pick a custom app, wallpaper or disk size.
Run `python build.py --help` and `python boot.py --help` for complete flags.

### Disks and display

Use `MEM` at the DDOS prompt to check the configured RAM and `DISKS` to
check mounted ext2 capacity and free space. To boot a named preset or an
existing legacy image:

```sh
python build.py --data-gib 16
python boot.py --uefi --ram-gib 8 --data-gib 16
python boot.py --uefi --data-image build/data.ext2  # Existing 4 MiB image
```

`build.py` preserves existing data disks. An explicit size on an existing
disk must match its virtual capacity. Use `--data-image PATH` to choose a
different filename, or `--data-format raw` in both commands to create and
attach a sparse raw ext2 disk. New disk sizes range from 1 to 32 GiB. The
host's allocated disk space grows as the guest writes to the image.
QCOW2 creation requires `qemu-img`; the `--data-format raw` build works
without it.

On a fresh checkout, set up the [desktop build dependencies](#busybox-runit-and-nano-x)
before building the UEFI desktop.
```text
sh tools/build-microwindows.sh
python build.py --desktop
python boot.py --uefi
```

To import a downloaded wallpaper, install Pillow (`python-pillow` on Arch)
and rebuild the system image with the desktop binaries already built.

```powershell
python -m pip install Pillow
python build.py --desktop --wallpaper "C:\Pictures\wallpaper.jpg"
python boot.py --uefi
```

The importer accepts JPEG, PNG, WebP, and other Pillow-readable formats. It
center-crops to 16:9 and stores a 320x180 BMP on B:. Nano-X scales it to the
screen, and the frosted panels sample its colors. For a persistent override,
place an uncompressed, bottom-up 24-bit BMP up to 320x180 at
`D:/wallpaper.bmp` and reopen NanoWM. With neither image present, DDOS uses
its built-in blue background. The repository ships the built-in background.

At the DDOS prompt, enter `NANOWM`. Click the **DDOS** button at the left
of the taskbar to open the app menu. Type a search and press Enter to open
the selected result, or click any visible result. Tab cycles through
matches. Calculator, Settings, Task Manager, File Manager, Notepad,
Calendar, Clock, and Snake also have desktop icons. Desktop and launcher icons are larger,
and NanoWM title bars, window borders, and close buttons have more room.
Buttons, cards, desktop tiles, and the launcher use rounded corners.
The dark blue panels sample the screen behind them when they open,
blur the sample, and blend it with a navy tint. The launcher refreshes
its sample on every opening. Open panels retain their snapshot when
they move. **Restart** and **Shutdown** are available
at the bottom of the popup on the default QEMU PC. Esc returns to the DDOS
prompt. Win/Cmd+R opens the centered, keyboard-first launcher. Type a
name or part of one, use the arrow keys or Tab to select, and press Enter.
The ranking prefers whole and prefix matches, then matches typed letters
in order. F3 also opens the launcher if the host intercepts Win/Cmd+R.

Settings shows the processor, firmware, PCI display adapter ID, display
mode, firmware-reported RAM, and the EDOS (Extended DOS Kernel) name.
Its render modes apply immediately. **Auto** uses SSE2 for eligible
shadow-buffer copies when the processor supports it. **Software**
uses the scalar copy. **CPU accelerated** explicitly selects SSE2
when available. Use the buttons or keys 1, 2, and 3. Text still uses
the CPU, with grayscale antialiasing for scalable app text and window titles. GPU
acceleration requires a DDOS driver for the detected display adapter.
Use **Window scale** to shrink or enlarge open DDOS desktop apps, the
taskbar, and desktop shortcuts. The range is 75% through 125% in 5%
steps. Use Left and Right to step through sizes, or press 0 or choose
**Reset 100%** to restore the default. The scale lasts for the
current desktop session. NanoWM title bars keep their fixed height and
the GOP resolution stays the same.
**Load font** accepts a guest path such as `D:/fonts/my-font.otf` or
`D:/fonts/my-font.woff`. Press Enter to apply, or F4 to cancel.
**Restore Inter** switches back to the bundled UI font. The loader
supports OpenType and WOFF 1.0 with guest paths up to 63 characters.
The choice lasts for the desktop session.

Task Manager refreshes its memory view automatically and reports mapped
RAM per native process and for the 25 MiB desktop task arena, alongside QEMU's
installed RAM. Use Page Up and Page Down when the list spans pages.

Press F2 to open Calculator or bring its window forward. Type `CALC`
from the DDOS prompt, or use `python boot.py --calculator` to open it
directly. Calculator supports mouse input and the number and operator
keys. Enter evaluates, Backspace deletes, N changes the sign, C clears,
and Q closes Calculator.

Calendar shows the current UTC month and highlights today. Use the arrow
buttons or Left and Right to browse months. **Today** or Home returns to
the current month. Clock shows the current UTC date and time and updates
once per second. Both apps use the guest RTC.

File Manager opens on `D:/`. Use the drive buttons to browse `B:/`,
`D:/`, or a mounted USB disk on `E:/`. Double-click a folder to open
it or a file to open it in Notepad. Enter opens the selected entry.
Right-click an entry for Open, Copy, Rename, Delete, and Paste, or
right-click empty space for New file, New folder, Refresh, and Paste.
New file creates an empty file. Rename and file or folder creation
accept names in the footer. Enter confirms and F4 cancels. Delete
removes files and empty folders. Copy and Paste transfer regular files
between writable destinations without overwriting existing files.

Notepad edits plain ASCII text files up to 32 KiB. Use Ctrl+N, Ctrl+O, and
Ctrl+S for New, Open, and Save, or use the toolbar to save under a new
name. It accepts LF and CRLF on input and saves with LF line endings.
Closing or replacing a document with unsaved edits prompts for a decision.

Snake uses the arrow keys or WASD to steer and Space to pause or resume.
It wraps across all four edges. Hitting its own body ends the game.
Use Start or Enter to begin. The game tracks your best score while its
window is open.

The taskbar displays date and time in UTC from the PC clock. Add
`--debug-log build/qemu.log` to the boot command to capture guest
diagnostics. QEMU uses a temporary copy of the system image, so the build
can replace it while the VM runs. If an older VM holds the original file
open, pass `--system-image build/system-desktop.ext2` to both scripts.

The QEMU launcher attaches three images. The x64 UEFI boot file is
built at `build/uefi/EFI/BOOT/BOOTX64.EFI`. The kernel reserves
`E:/` for an optional USB disk.

| Drive | Purpose |
| --- | --- |
| `A:/` | FAT12 boot medium at `build/ddos.img`. Its reserved sectors hold the bootloader and flat kernel. |
| `B:/` | Read-only ext2 system image at `build/system.ext2`, with `bin`, `etc`, `fonts` and `tmp` directories. |
| `C:/` | Reserved for swap. Native path calls return `ENODEV`. |
| `D:/` | Persistent ext2 data in `build/data-32g.qcow2` by default. Rebuilding preserves it. |
| `E:/` | Optional ext2 USB 2.0 mass-storage volume detected at boot. Native path calls return `ENODEV` when absent. |

Native absolute paths default to `B:/`. Explicit drive-qualified paths
select their mount. `/dev/null` and `/dev/zero` use kernel nodes. `/dev/console` and
`/dev/tty` both connect to the DDOS console. UEFI exposes `/dev/fb0`
when the GOP framebuffer fits the mapping described below. `/tmp` supports a small RAM file shared by tasks in the current native session.
Relative paths follow the program's current directory. Programs start
in the shell's ext2 data directory when launched with `RUN`.

Use repeatable `--file` options to add native ELF programs or other files to
`B:/bin`.

```powershell
python build.py --file path/to/hello.elf
```

## Shell and filesystem

The DDOS shell starts on `D:/` when the data volume mounts.
Use drive-qualified paths with forward slashes, such as `D:/documents` or
`B:/bin`. The prompt displays the current directory in this format.
The shell accepts backslashes in existing DOS paths as well. Its input
line holds 255 characters. Native commands accept up to 31 arguments
after the executable name, subject to the 768-byte startup buffer shared
by strings and the initial argument and environment tables.
`HELP` lists the current commands with their syntax. Use `SHUTDOWN`
to power off or `REBOOT` to restart the default QEMU PC, on BIOS or UEFI.

```text
mkdir D:/documents
cd D:/documents
write hello.txt Hello from DDOS
ls
type hello.txt
cd ..
dir
```

`LS` and `DIR` list a directory. `CD` accepts relative and absolute ext2 paths,
including `..`. Names on ext2 are case-sensitive. `MKDIR` and `WRITE` create
new entries on the DDOS-formatted image. `WRITE` takes a space-free path
followed by optional text. Use `DEL` for files, `RMDIR` for empty
directories, and `REN` for same-drive renames. Renaming to a name already
in use fails. DDOS can expand a writable directory up to 12 blocks.
The DOS and native file APIs can write through single and double indirect
blocks. The write path supports logical files up to 64 MiB. Writable DDOS data
images use 1 KiB blocks and allocate files and inodes across block groups.
The original 4 MiB single-group images are still writable.

The reader supports ext2's 1, 2, and 4 KiB block sizes, regular files,
directories, sparse blocks, and direct and indirect block pointers.
Compatible external ext2 images mount read-only. Symlink traversal is
unimplemented. The block layer dispatches sector reads, writes, and
flushes to both ATA and USB drivers. The ATA PIO driver accesses the
system image on the secondary IDE master and the data image on the
primary IDE slave.

### USB 2.0 storage

Create an optional raw USB disk and attach it to QEMU with these commands.

```powershell
python -c "from pathlib import Path; from tools.mkext2 import create_if_missing; create_if_missing(Path('build/usb.ext2'))"
python boot.py --uefi --usb-image build/usb.ext2
```

The EHCI driver probes PCI bus 0 and uses polled control and bulk transfers.
DDOS mounts one directly connected high-speed device with a 512-byte
logical sector, SCSI transparent commands, and Bulk-Only Transport.
The ext2 filesystem starts at sector zero. Only the supported DDOS data
layouts are writable. Partition tables, USB hubs, and runtime hotplug are
pending.

## Bootloader and CPU state

| Boot path | Firmware entry and handoff |
| --- | --- |
| BIOS | A NASM boot sector loads the kernel from reserved FAT12 sectors, installs a GDT, and enables protected mode. The kernel uses 32-bit code and data segments. The BIOS bridge temporarily returns to real mode for firmware calls. DOS COM and MZ programs run in the protected-mode emulator. |
| UEFI | `BOOTX64.EFI` is a 64-bit UEFI application. It queries GOP, prefers the smallest supported mode at or above 1280x720, and passes the selected linear framebuffer to the kernel. After `ExitBootServices`, the assembly entry switches to 32-bit compatibility code, disables paging, clears long mode and PAE, then enters the 32-bit protected-mode kernel. |

The kernel starts with paging and PAE inactive on both paths. The privilege
self-test temporarily turns on non-PAE paging. IA32 (32-bit) UEFI firmware
is unsupported. On real hardware, copy `BOOTX64.EFI` to
`EFI/BOOT/BOOTX64.EFI` on a FAT-formatted EFI system partition and disable
Secure Boot for this unsigned image.

## x86 privilege domains

| Layer | What runs |
| --- | --- |
| 0 | Kernel, built-in drivers, console, and transition handlers from the OS build |
| 1 | Disk tools and DOS VM sessions granted one disk by the local console's `DOAS` command |
| 2 | Ordinary native programs, including DOS VM sessions and the doas client before authorization |

Ring 1 and Ring 2 programs run with bounded segments, with the ordinary
kernel unmapped and `IOPL=0`. The kernel switches the native mappings to
the scheduled process. The transition code and descriptor metadata are
read-only under `CR0.WP`. `INT 80h` uses a DPL-2 interrupt gate and
returns through the kernel's dedicated entry stack. `RINGS` runs
built-in diagnostics on BIOS and UEFI. Its Ring 1 diagnostic briefly
receives port `0x80` access. Native doas jobs receive no port permissions.

Layer 0 has no external driver loader or signature enrollment mechanism.
Its drivers are linked into the kernel by the host build. COM/EXE instructions
are interpreted in an isolated native process. The firmware bridge serves
kernel firmware calls only.

### doas

The DDOS-native doas client is installed in `B:/bin`. At the DDOS console:

```text
DOAS CFDISK \\.\PhysicalDrive2
DOAS AUTO-PART /dev/sdc
DOAS DOS disktool.exe /dev/sdc
```

The local console is the authorization point. DDOS currently has no account
or password database. Commands started from BusyBox, Lua, or another
ordinary native process have no console authorization token. The kernel
consumes the token on one request and loads a trusted disk tool or DOS VM
from the read-only system disk. The resulting Ring 1 task can
write only the selected unmounted physical disk and cannot fork or exec.
The system disk and mounted volumes are protected. Ring 2 can inspect
physical disks and run cfdisk on regular disk-image files it can write.

## MiniSkia

[MiniSkia](ddos/graphics/miniskia/README.md) is an independent scalar C11
renderer for offscreen memory. Phase 1 provides checked surfaces, clipping,
premultiplied color, copying, source-over blending and opaque output conversion.
Phase 2 adds filled and stroked rectangles, rounded rectangles, circles,
ellipses and round-capped lines with optional 4×4 antialiasing. Phase 3
adds [Bézier paths and affine transforms](ddos/graphics/miniskia/API.md#phase-3-paths-and-affine-transforms),
even-odd and nonzero fills, and per-draw path clipping. Phase 4 adds
[paints and images](ddos/graphics/miniskia/API.md#phase-4-paints-and-images),
opacity, twelve Porter-Duff modes and nearest or bilinear scaling.
EDOS builds use i386. An experimental x86_64 library can be checked
alongside it with `python tools/build_miniskia.py --arch all --test`.

```sh
python tools/build_miniskia.py --test --scalar
python tools/build_miniskia.py --bench
```

The first command builds `build/libminiskia.a`, runs host pixel tests and
links two i386 test programs. See the [guest checks](docs/ddos/24-testing.md#miniskia-in-edos)
to run both in QEMU. The archive requires no glibc, musl, upstream Skia
checkout or desktop renderer. Host tests use the host compiler and runtime.
Use `python build.py --miniskia` to build the archive alongside DDOS. It
stays separate from Nano-X and NanoWM and is never installed automatically.

[Public C API](ddos/graphics/miniskia/API.md) ·
[Memory limits](ddos/graphics/miniskia/DEPENDENCIES.md) ·
[Source and licensing](ddos/graphics/miniskia/UPSTREAM.md)

## Native C runtime

Run `RUN` in the DDOS shell to start the default C demo as Ring 2 code.
Build your own small program with `python build.py --app path/to/app.c`
and include `<ddos.h>`. The build links it with the startup code and
minimal C library in `ddos/sdk/` and installs it at `B:/bin/ddosapp`.

New DDOS programs can use `NtCall` with the [EDOS service identifiers](edos/include/edos/services.h).
The [synchronous handle API](ddos/sdk/include/winbase.h) includes `ReadFile`,
`WriteFile`, `CloseHandle`, `GetStdHandle` and `GetCurrentProcessId`.
The `INT 80h` gateway translates Linux i386 numbers to the same native
services through the [compatibility table](edos/abi/linux_i386/syscalls.c).
`EAX` carries the number or result. Arguments are in `EBX`, `ECX`,
`EDX`, `ESI`, `EDI`, and `EBP`. Errors are negative errno values.
The C library covers file I/O, vector reads and writes, seek, heap and anonymous
memory mapping, TLS setup, and basic memory and string routines.
The [SDK memory and math reference](docs/ddos/06-sdk.md#native-memory-and-math)
covers the single-threaded heap, checked array resizing and binary32 math.

| Interface | Implemented behavior |
| --- | --- |
| Processes | `fork`, `execve`, `wait4` for a child PID or any child, `exit`, `exit_group`, PID and parent lookup |
| Signals | Standard signals with `rt_sigaction`, `rt_sigprocmask`, legacy `sigreturn`, and `kill`. Supports simple handlers and SIGCHLD delivery. |
| Memory and TLS | `brk`, `mmap2`, `mprotect`, `munmap`, `set_thread_area`, and `set_tid_address` |
| Files and descriptors | `open`, `openat`, `read`, `readv`, `write`, `writev`, `close`, `dup`, `dup2`, `_llseek`, `stat64` family, `chdir`, `mkdir(at)`, `getdents64`, `unlink(at)`, `rmdir`, `rename(at/at2)`, advisory `flock`, and file flush through `fsync` and `fdatasync`. Path syscalls with a directory descriptor accept `AT_FDCWD`. Open entries and active working directories return `EBUSY` on deletion. Renames preserve existing destination files and return `EXDEV` across volumes. |
| IPC and timing | `pipe`, `pipe2`, `poll`, `_newselect`, relative `nanosleep`, and monotonic or RTC-backed `clock_gettime`. `fcntl` supports descriptor duplication, nonblocking I/O, append, and close-on-exec. |

The scheduler runs up to 24 native processes. A PIT interrupt preempts
user code about every 10 ms. Each task has private memory, register and
FPU state, and TLS. Forked descriptors share offsets and status flags.
System calls remain non-preemptible in Ring 0. Blocking pipe and console
I/O and timer waits yield to other tasks. File writes may return a
partial count so the kernel can schedule other tasks between chunks.
BIOS requires about 40 MiB of contiguous extended memory for the native
task images, executable staging, and runtime metadata.

`set_thread_area` supplies one DPL-2 data descriptor. The DDOS C library
and the locally built musl archive load it with selector RPL 2.

The native loader reads static i386 ELF32 executables directly from ext2.
It maps multiple PT_LOAD segments at their linked addresses, zeros BSS,
leaves gaps unmapped, and passes argv, environment, and the program-header
metadata in the auxiliary vector. Apps have 1.5 MiB image windows
including stack and heap. The desktop server has a 2 MiB image window
for its rendering and font engine. The original DDOS link layout retains its
compact memory layout. The bundled musl programs target i686 with SSE2.
Dynamic linking and PIE are pending.

### Syscall migration

[EDOS service identifiers](edos/include/edos/services.h) cover 89 native
services. The i386 adapter maps 71 Linux numbers to those services. The
[EDOS syscall map](docs/edos/11-services.md#syscall-map) lists the native and Linux i386
numbers, Windows-style native names, DOS interrupt functions and a
migration order based on breakage risk.

## Networking in QEMU

`boot.py` attaches a polled ISA NE2000 at I/O port `0x300` to QEMU user
networking. EDOS uses static addresses. The Wi-Fi bridge is optional.

| Protocol | Guest | QEMU gateway | Discovery |
| --- | --- | --- | --- |
| IPv4 | `10.0.2.15` | `10.0.2.2` | ARP |
| IPv6 echo | `fec0::15` | `fec0::2` | ICMPv6 neighbor discovery |

Test the local gateway first. A reply confirms the guest NIC and echo path.
Then try an external IP and a name. Internet ICMP depends on QEMU, host
permissions, routing and the destination. An echo timeout alone says
nothing about whether a web server accepts HTTP.

```text
ping -c 3 10.0.2.2
ping6 -c 1 fec0::2
ping -c 1 1.1.1.1
ping -c 1 google.com
ping -c 1 duckduckgo.com
ping -c 1 bing.com
ping -c 1 huggingface.co
```

Cloudflare DNS uses UDP over IPv4 to `1.1.1.1` with `1.0.0.1` on timeout.
The resolver requests A or AAAA records and returns the first matching
address. Eight cache slots distinguish the name and record type. Each entry
expires at the shortest TTL seen through that answer, capped at five minutes.
Pinging the resolver checks reachability. DNS queries populate the cache.

### Lua ping and ping6

Build with `--lua` or `--all`. The system image installs the same
[Lua script](ddos/programs/ping.lua) as `B:/bin/ping` and `B:/bin/ping6`.
The DDOS shell and BusyBox can both run it. Use `PING --help` for syntax.
**By default it runs continuously. Press Ctrl-C or Esc to print statistics
and stop.** For scripts, specify a count or deadline.

```text
ping -c 4 -i 0.5 -s 32 -t 48 -p a5 10.0.2.2
ping -4nq -c3 -I eth0 google.com
ping -v -W 2 -w 5 -c 3 huggingface.co
ping -6 -c1 ::1
ping6 -c 2 -I fec0::15 fec0::2
```

| Option | Behavior |
| --- | --- |
| `-4`, `-6` | Choose IPv4 or IPv6. Names default to IPv4 with `ping` and IPv6 with `ping6`. IPv6 literals select IPv6 automatically. |
| `-c COUNT` | Send at most COUNT requests. Zero or omitted means continuous. |
| `-s BYTES` | Data size excluding the 8-byte echo header. Default 56, range 0–1472 for IPv4 and 0–1452 for IPv6. |
| `-i SECONDS` | Interval between sends. Default 1 second. Fractional seconds are accepted down to 0.2. |
| `-A` | Schedule the next request on reply, with at least 200 ms between sends. |
| `-t TTL` | IPv4 time to live or IPv6 hop limit from 1 to 255. Default 64. |
| `-I SOURCE` | Select the configured `eth0` / `ne2000` interface or its guest IP. For loopback use `lo`, `127.0.0.1` or `::1`. |
| `-W SECONDS` | After the last counted send, wait this long if no reply has arrived. Default 10 seconds. With prior replies the wait is twice the longest RTT, at least one second. |
| `-w SECONDS` | Overall echo deadline after resolution. Zero disables the deadline. |
| `-p HEXBYTE` | Fill the payload with a byte such as `a5` or `0xff`. Default zero. |
| `-n` | Numeric reply addresses, already the default. No reverse lookup is performed. |
| `-q`, `-v` | Quiet prints the header and summary only. Verbose adds configuration and diagnostics. The options are mutually exclusive. |
| `-h`, `--help`, `--` | Show usage or end option parsing with `--`. |

The summary includes packets sent and received, duplicates, loss and
minimum, average and maximum round-trip times. The timer has millisecond
resolution and includes polling delay. Duplicate replies affect timing
but do not reduce packet loss. Lua keeps the last 1,024 sequence slots.
Exit status is 1 on errors, no replies, or fewer than the requested count
when a deadline is set. Otherwise it is 0.

The options follow BusyBox ping. EDOS has one external interface, no
fragmentation and no IPv6 extension-header processing. Loopback and
guest-local echoes stay inside EDOS. The network stack shares one receive
queue, so concurrent clients can miss packets. With no compatible Lua
module, `PING HOST` falls back to the original one-shot IPv4 program.
That fallback has no option parser or `PING6`.

### TCP and HTTP

```text
http example.com
http http://10.0.2.2:8000/index.html
```

The second example requires a host HTTP server on port 8000. HTTP prints
the raw HTTP/1.0 GET response including headers. TLS, redirect following
and chunk decoding are absent. A successful ping to a service such as
Hugging Face does not establish an HTTPS session.

The [Winsock-style SDK](ddos/sdk/include/winsock.h) exposes blocking IPv4
operations. Linux i386 callers can use AF_INET SOCK_STREAM socket, connect,
read, write and close. One TCP connection can be active at a time. TCP has
no retransmission or nonblocking readiness support. DNS and TCP polling
can stall other tasks during a timeout.

The [checksum routine](edos/kernel/io/checksum.h) adapts
[NetBSD ping](https://github.com/NetBSD/src/blob/trunk/sbin/ping/ping.c).
Include its license notice with binary distributions.

### Wi-Fi in QEMU

The Wi-Fi driver and `wifi` command are built into every image. To configure
the Linux NetworkManager bridge while building, run

```sh
python build.py --wifi
python boot.py
```

Choose **1** to use the host's active Wi-Fi profile at each boot, **2** to
enter a saved profile UUID, or **3** for read-only access. Find saved UUIDs
with `nmcli -f NAME,UUID,TYPE connection show`. If more than one Wi-Fi
connection is active, select a UUID explicitly.

For unattended builds use `--wifi current`, `--wifi UUID` or `--wifi readonly`.
The choice stays under `build/` on the host and applies only to that system
image. A plain rebuild clears it. Use the same options on `boot.py` to
override the choice for one run. `python boot.py --wifi` prompts again,
`--wifi-profile UUID` remains supported and `--no-wifi` disables the bridge.

Inside DDOS, `wifi status` shows connection state and `wifi list` shows
nearby networks. With a selected profile, any guest program can request
activation of that one host profile using `wifi connect`. This can change
the host connection. Selecting a profile alone does not switch networks.
NetworkManager keeps credentials on the host. The bridge uses COM2 and
requires Linux with `nmcli`. QEMU internet access follows the host route
even when the bridge is disabled.

## Local pipes and Nano-X transport

Musl and BusyBox use byte-stream pipes through the Linux syscall ABI.
DDOS also accepts case-insensitive Windows-style names such as
`\\.\pipe\desktop`. Open a name with `O_CREAT | O_EXCL | O_RDWR` to
create a server endpoint, then open the same name with `O_RDWR` for one
duplex client connection. Closing the peer allows pending data to drain
before EOF. DDOS supports 16 pipe pairs with 4 KiB per direction.

The local `AF_UNIX` stream adapter routes `socket`, `bind`, `listen`,
`connect`, and `accept` to the same pipe queues. Nano-X can use its
existing local socket protocol. Named pipes and sockets expose distinct
interfaces, similar to the split in Wine.
[Wine named pipes](https://github.com/wine-mirror/wine/blob/master/server/named_pipe.c) and
[Wine sockets](https://github.com/wine-mirror/wine/blob/master/server/sock.c).

## Bundled programs

### htop

`tools/setup-references.sh` pins [htop 3.5.3](https://github.com/htop-dev/htop/tree/3.5.3)
in `.ref/htop`. Build it after the DDOS musl sysroot. The build needs the
host Autotools and reuses the static DDOS ncurses build.

```sh
sh tools/setup-references.sh
sh tools/build-musl.sh
sh tools/build-htop.sh
python build.py
```

Run `HTOP` at the DDOS prompt or `htop` in the BusyBox shell. The monitor
reports tasks in its current native session. To watch other programs
started by the same shell, launch htop from that shell.

The port follows the FreeBSD process-table backend's snapshot model.
[DDOS native libc](ddos/sdk/process_status.c) reads the kernel's native task
snapshot, and the [user-space BSD adapter](ddos/sdk/compat/bsd_process.c)
provides process records to htop. The terminal UI links statically with
the DDOS musl build and ncurses. The process list shows PID, execution
layer, state, CPU time and usage, and mapped memory. The memory bar
reports the reserved native task arena. CPU usage measures scheduled
native execution on the guest CPU. Swap, load averages, and process
priority controls are unavailable.

### Lua

Build the static i686 musl interpreter and bytecode compiler after setting
up the DDOS musl sysroot. The build script verifies the pinned Lua 5.5.1
release archive. [Lua source releases](https://www.lua.org/ftp/)

```sh
sh tools/build-musl.sh
sh tools/build-lua.sh
python build.py
```

The image builder installs `B:/bin/lua` and `B:/bin/luac` when the build
outputs are present. Use `--lua FILE` or `--luac FILE` to supply a static
i386 build. At the DDOS prompt:

```text
LUA
LUA -e "print(6 * 7)"
LUA D:/hello.lua "script argument"
LUAC -o D:/hello.luac D:/hello.lua
LUA D:/hello.luac
```

The [Lua networking binding](ddos/ports/lua/edos_net.c) preloads
`require("edos.net")`. For a one-shot IPv4 check from the Lua prompt, run

```lua
net = require("edos.net")
ip = assert(net.DnsQueryA("example.com"))
print(assert(net.IcmpSendEcho(ip)), "ms")
```

The one-shot calls return an IPv4
integer and elapsed milliseconds respectively, or `nil, errno` on failure.
[Lua ping](#lua-ping-and-ping6) uses `ResolvePeer` for packed addresses,
`IcmpSend` and `IcmpReceive` for independent probes, `GetTickCount64` for
elapsed time and `WaitForCancel` for interruptible waits. EDOS handles
packets, checksums and neighbor discovery. Lua handles options, scheduling,
reply accounting, output and exit codes.

To repeat the snapshot stress test, run

```sh
python build.py --lua --file tools/tests/stress.lua
python tools/tests/network.py --lua-stress
```

The test compiles the script to bytecode inside QEMU, executes recursive
Fibonacci, allocates and sorts 100,000 records across 100 batches, checks
garbage collection and sends 1,000 coroutine-driven echoes to the local
QEMU gateway. Add `--live` for one DNS-backed ping per public target.

Use `Ctrl-D` at an empty prompt or enter `os.exit()` to return to DDOS.
Relative script and output paths use the selected ext2 drive and directory.
`require` searches that directory and `B:/lib/lua/5.5` for Lua source
modules. The static build supports Lua modules and compatible bytecode.
Native shared-library modules and POSIX shell subprocess APIs are
unavailable in the DDOS runtime.

### cfdisk

`sh tools/build-cfdisk.sh` builds util-linux cfdisk and ncurses against the
i686 musl sysroot from `tools/build-musl.sh`. The build verifies pinned
upstream release archives and needs `curl`, `patch`, and the host ncurses
tools `tic` and `infocmp`. Run `python build.py` to install the resulting
`build/cfdisk` in `B:/bin`, or use `--cfdisk FILE` to supply a static i386
build.

Run cfdisk from the DDOS prompt on BIOS or UEFI. Supply a disk explicitly.

```text
CFDISK -r \\.\PhysicalDrive0
DOAS CFDISK \\.\PhysicalDrive2
CFDISK D:/disk.img
```

`PhysicalDrive0` addresses the ATA data disk, `PhysicalDrive1` addresses
the ATA system disk, and `PhysicalDrive2` addresses USB mass storage, such
as an image attached with `boot.py --usb-image`. The raw disk handles use
DDOS's block drivers. The Linux i386 compatibility layer translates the
block requests used by musl and libfdisk. Mounted volumes open read-only.
cfdisk writes and flushes the table on disk. DDOS currently mounts ext2
whole-disk volumes and does not mount individual partitions from that table.

The same build installs `auto-part` in `B:/bin`. It creates a GPT with one
aligned data partition using the available disk space. It refuses mounted
disks, detected partition tables or filesystem signatures, and nonzero data
in the sectors reserved for GPT metadata. It creates the partition table
without formatting the partition.

```text
DOAS AUTO-PART /dev/sdc
DOAS AUTO-PART \\.\PhysicalDrive2
```

The compatibility names `/dev/sda`, `/dev/sdb`, and `/dev/sdc` map to
`PhysicalDrive0`, `PhysicalDrive1`, and `PhysicalDrive2`, respectively.

### BusyBox, runit, and Nano-X

Run `sh tools/setup-references.sh` to populate missing upstream Git
checkouts under the ignored `.ref/` directory. The script pins musl,
BusyBox, runit, Microwindows, FreeType, htop, and the MS-DOS reference to known
revisions and preserves existing checkouts. Use a POSIX build shell, GNU
Make, a host C compiler, and LLVM on PATH. On Arch x86-64 the musl build can
seed its i686 sysroot from the installed Linux UAPI headers and GCC's
32-bit runtime objects.

```sh
sh tools/setup-references.sh
sh tools/build-musl.sh
sh tools/build-busybox.sh
sh tools/build-runit.sh
sh tools/build-microwindows.sh
python build.py --desktop
```

The builder installs the available static ELF32 outputs as regular files
in `B:/bin`. Use `--busybox FILE`, `--runit DIR`, or `--microwindows DIR`
to use explicitly supplied binaries. BusyBox provides `busybox` and
`sh` with the [Hush and applet configuration](ddos/ports/busybox/busybox.config).
The runit tools are `runit`, `runit-init`, `runsvdir`, `runsv`, and `sv`.
The graphics build installs `nano-X`, `nanowm`, `taskbar`, `calculator`,
`settings`, `task_mgr`, `file_manager`, `notepad`, `calendar`, `clock`, `snake`, and the `desktop` launcher.

The native loader also accepts scripts whose shebang names an absolute
ELF interpreter path. The image includes executable runit stages in
`B:/etc/runit`, the login shell service in `B:/etc/service/shell/run`,
and a console login profile.

The default boot opens the DDOS prompt. Use `NANOWM` there to open
the UEFI desktop. For the experimental init session, run `python boot.py --runit`
to start UEFI with runit as PID 1, or enter `RUNIT` from the DDOS prompt.
Build the image with BusyBox and runit first. Stage 2 starts a BusyBox console
on `D:/` when available and restarts the shell after `exit`. At the BusyBox
prompt, enter `desktop` to start Nano-X, NanoWM, and the taskbar under the
same runit session. Press Esc to close the desktop and return to that shell.
The native
`getcwd` syscall returns paths like `/D:/docs`, which native file calls
accept alongside `D:/docs`.

General `runsvdir` service supervision still needs writable service state,
FIFO and file-lock support. Full terminal job control and runit's guest
shutdown path are also pending.

## DOS programs

Build the DOS emulator against the i686 musl sysroot, then include any
COM or MZ EXE files you want to run. The emulator uses
[libx86emu 3.7](https://github.com/wfeldt/libx86emu/tree/3.7).

```sh
sh tools/build-musl.sh
sh tools/build-dosvm.sh
python build.py --file path/to/HELLO.COM
```

At the DDOS prompt, run `HELLO.COM` directly or type
`DOS HELLO.COM arguments`. The emulator is available on BIOS and UEFI. It
runs in Ring 2 by default and interprets the DOS program in a private 64 KiB
memory region. The loader provides a PSP and command tail and applies MZ
relocations. DOS console and file calls use DDOS services. BIOS teletype
output and blocking keyboard input are also translated.

For a disk utility that uses BIOS disk services, use
`DOAS DOS disktool.exe /dev/sdc` from the local console. This grants one
unmounted disk, exposed as BIOS drive `80h`. The emulator starts in Ring 2
and enters Ring 1 only when it issues a valid transfer to that disk.
The disk gateway translates CHS and extended LBA reads and writes. Direct
I/O-port instructions are blocked in both modes. A Ring 2 DOS program's
BIOS disk calls return an error.

| Vector and function | Input | Behavior |
| --- | --- | --- |
| `INT 20h` or `INT 21h` / `AH=00h` | None | Return to the shell with exit status zero |
| `INT 21h` / `AH=02h` | Character in `DL` | Write the character to the console and return it in `AL` |
| `INT 21h` / `AH=09h` | `DS:DX` points to a `$`-terminated string | Write the string to the console |
| `INT 21h` / `AH=30h` | None | Return DOS version 4.00 in `AL:AH` and clear `BX` and `CX` |
| `INT 21h` / `AH=4Ch` | Exit status in `AL` | Return to the shell with that status |

### ext2 file calls

DOS file handles access the ext2 data volume.
Use `D:/documents/report.txt` for an absolute path or `report.txt` for a
path relative to the program's current ext2 directory. A DOS program starts
with the shell's ext2 directory. Its DOS change-directory calls affect the
program only. DOS lookup folds ASCII case and prefers an exact match.
The native ext2 shell uses case-sensitive names.

For the calls below, carry clear means success. On error, carry is set and
`AX` contains a DOS error code. File handles are local to the running program.

| `AH` | Operation | Registers |
| --- | --- | --- |
| `39h`, `3Bh` | Make or change directory | `DS:DX` points to a null-terminated path |
| `3Ch`, `5Bh` | Create or truncate (`3Ch`) or create a new file exclusively (`5Bh`) | Path in `DS:DX`, normal or archive attribute in `CX`, handle returned in `AX` |
| `3Dh` | Open an existing file | Path in `DS:DX`, access in `AL` (`0` read, `1` write, `2` read/write), handle returned in `AX` |
| `3Eh`, `68h` | Close or commit a handle | Handle in `BX`. Writes are flushed before the call returns |
| `3Fh`, `40h` | Read or write bytes | Handle in `BX`, count in `CX`, buffer in `DS:DX`, bytes transferred in `AX` |
| `42h` | Seek relative to start, current position, or end | `AL` selects origin (`0`/`1`/`2`), handle in `BX`, signed offset in `CX:DX`, new position in `DX:AX` |
| `43h` / `AL=00h` | Read file attributes | Path in `DS:DX`, attributes in `CX` |
| `45h`, `46h` | Duplicate a file handle and share its position | Handle in `BX`, new handle in `AX` for `45h` or target handle in `CX` for `46h` |

A zero-byte write sets the file length to the current position.
`AH=40h` can write ext2 files through single and double indirect blocks,
and writes to console handles `1` and `2`. File rename,
deletion, directory enumeration through Find First/Next, sharing modes,
and FCB calls are unimplemented. Calls outside the implemented set return
carry set and `AX=0001h`. Native protected-mode applications use the separate INT 80h interface.

## VFS and device access

The drive table routes kernel and native paths to FAT12, ext2, and RAM-backed
nodes. The DOS file handle table exposes the ext2 data volume to emulated programs
through the INT 21h adapter.

The BIOS console uses firmware video and keyboard interrupts through the
real-mode bridge. The UEFI console writes pixels directly to the GOP
framebuffer and polls a PS/2 keyboard. Native programs can use
`/dev/console` or `/dev/tty` for console I/O. `/dev/fb0` supports Linux
`FBIOGET_FSCREENINFO`, `FBIOGET_VSCREENINFO`, and a shared full-device
mapping for a page-aligned GOP framebuffer of up to 8 MiB. Nano-X draws
into a RAM shadow and asks the kernel to present the changed rectangle
after app paint transactions complete. The taskbar repaints the clock when the minute
changes. GOP presentation uses a software copy and has no hardware
page flip or vertical synchronization. The UEFI
PS/2 driver separates keyboard and mouse traffic and presents the
mouse as `/dev/mouse0` when the auxiliary device responds. Reads return
one three-byte PS/2 report with relative movement and button state.
The Nano-X driver supports left, right, and middle buttons. See the
[Linux PS/2 mouse driver](https://github.com/torvalds/linux/blob/master/drivers/input/mouse/psmouse-base.c)
and [FreeBSD psm driver](https://github.com/freebsd/freebsd-src/blob/main/sys/dev/atkbdc/psm.c).

The UEFI console uses an antialiased ASCII raster of JetBrains Mono Regular.
The desktop bitmap fallback uses the public-domain [font8x8 bitmap font](https://github.com/dhepper/font8x8).

## Toolchain and source layout

EDOS links the scheduler, memory manager, executable loader, filesystems,
device drivers, and ABI handlers into one kernel image per firmware
target. Task, descriptor, IPC, console, and desktop-session modules own
their respective state. The current build links the bootstrap shell into
EDOS and starts runit or the desktop through the linked session code.

| Command | Output |
| --- | --- |
| `python -m tools.build_edos` | EDOS kernel, BIOS boot image, UEFI application, and both kernel link maps |
| `python build.py` | EDOS boot artifacts, DDOS native apps, packaged ext2 system disk, and a persistent data disk if one needs to be created |
| `python boot.py --uefi` | Boots the assembled DDOS system in QEMU with UEFI and GOP |

The link maps are `build/kernel.map` and `build/uefi-kernel.map`.

Clang builds the freestanding kernel for `i386-none-elf` in 32-bit mode.
NASM assembles the BIOS boot sector, x86 entry points, and UEFI payload.
`ld.lld` links the ELF32 kernel with [the x86 linker script](src/arch/x86/kernel.ld).
`llvm-objcopy` extracts the flat kernel images used by the bootloaders.
The x64 UEFI loader is built separately with Clang and linked as a
PE/COFF EFI application by `lld-link`. ELF is a build intermediate.
The DOS loader runs 16-bit COM and small MZ EXE binaries from `B:/bin`
on BIOS and UEFI. Native applications use the static ELF32 loader.

### Directory structure

```text
DDOS/
├── build.py                   Distribution builder, feature selection and image paths
├── boot.py                    QEMU launcher, firmware, storage and Wi-Fi options
├── edos/
│   ├── abi/
│   │   ├── native/            Service gateway, dispatch, exits and restarts
│   │   ├── dos/               DOS emulator and disk calls
│   │   └── linux_i386/        Linux number translation and socketcall decoding
│   ├── include/edos/          Public services.h, net.h and device/process interfaces
│   └── kernel/
│       ├── exec/              ELF loading, shebang handling and process startup
│       ├── io/                Files, devices, pipes, local IPC, net.c and checksum.h
│       ├── mm/                Task memory and address validation
│       ├── security/          doas authorization
│       ├── startup/           Desktop session
│       └── task/              Scheduler, deadlines, signals and accounting
├── src/
│   ├── arch/x86/              Privilege transitions, clock, power and linker script
│   ├── boot/                  BIOS and x64 UEFI loaders
│   ├── drivers/               NE2000, COM2 Wi-Fi bridge, ATA, EHCI, PS/2 and video
│   ├── fs/                    VFS routing, FAT12 and ext2
│   ├── include/               Private kernel and driver headers
│   └── kernel/                Bootstrap shell, console and DOS file services
├── ddos/
│   ├── desktop/               Nano-X integration and desktop applications
│   ├── graphics/miniskia/     Independent C11 pixel and shape renderer
│   ├── ports/                 Port recipes, patches and shared build helpers
│   │   └── lua/               Lua 5.5.1 build, interpreter patch and edos_net.c
│   ├── programs/              ping.lua, net.c, doas, dosvm, auto-part and demo
│   └── sdk/                   CRT, libc and compatibility adapters
│       └── include/           ddos.h, winbase.h, winsock.h and process helpers
├── system/                    Fonts, login profile, runit stages and services
├── tools/
│   ├── build_features.py      Port selection, dependencies and cached outputs
│   ├── build_edos.py          Kernel components, BIOS and EFI builds
│   ├── system_image.py        B:/ packaging and Lua ping selection
│   ├── disk_image.py          Persistent disk creation and inspection
│   ├── wifi.py                Host profile selection and NetworkManager bridge
│   └── tests/                 ABI, ports, Wi-Fi, QEMU, Lua and ping checks
├── docs/
│   ├── edos/                  Kernel chapters and implementation walkthroughs
│   ├── ddos/                  Distribution, SDK, desktop and program guides
│   └── README.md              Reading paths and verification commands
├── site/                      Website and component documentation
├── .ref/                      Local upstream checkouts, generated on demand
└── build/                     Generated images, binaries, link maps and host settings
```

Native applications include SDK headers from `ddos/sdk/include` and EDOS
ABI headers from `edos/include`. Headers under `src/include` are for
the kernel build. The process snapshot structure lives in EDOS, while
`<ddos/process_status.h>` declares the SDK function that reads it.

The `tools/build-*.sh` commands invoke the corresponding recipes in
`ddos/ports`. The htop and cfdisk recipes use the same ncurses build and
terminal description under `ddos/ports/ncurses`.

### EDOS modularization

| Stage | Status | Work and validation |
| --- | --- | --- |
| 1 | Complete | Separated the EDOS and DDOS build entry points. Compared kernel binaries and ELF layouts with the baseline and ran BIOS and UEFI smoke tests. |
| 2 | Complete | Split public ABI headers from kernel headers and grouped the SDK and port recipes. Rebuilt ports and ran a public-header-only SDK client on BIOS and UEFI. |
| 3 | Complete | Split the native runtime into EDOS subsystems and routed Linux i386 calls through the compatibility adapter. Ran the native runtime regression on BIOS and UEFI and checked NanoWM startup and return on UEFI. |
| 4 | Deferred | Explicit VFS mount and file references and a shared authorization check for native and emulated disk writes. |
| 5 | Complete | Documented the current architecture and build paths in the README and website and verified the site build and source links. |

Moving the bootstrap shell and desktop startup policy into DDOS userspace
and providing a standalone EDOS diagnostic boot are future work.

The [native runtime smoke program](tools/tests/native_runtime.c) checks
fork, exec, wait, descriptor sharing and close-on-exec, blocking pipes,
poll timeouts, signal delivery, memory protection, and local sockets.
Build it with the static i386 musl toolchain, name the binary
`stage3check`, and pass it to `build.py --file`. On a disposable data
disk, run `RUN /bin/stage3check` under both BIOS and UEFI.

## QEMU smoke checks

### Build, ABI and Lua checks

Run these from the repository root. The last command uses a host Lua
interpreter with Lua 5.3 or newer. These checks require no internet access.

```sh
python -m unittest tools.tests.test_docs tools.tests.test_build_features tools.tests.test_wifi
python tools/tests/syscall_map.py
lua tools/tests/ping.lua
```

The Lua test supplies deterministic replies, delays, duplicates and
ICMP errors to verify scheduling, loss and exit status.

### Guest network regression

```sh
python build.py --all --no-wifi --file tools/tests/stress.lua --system-image build/test.ext2
python tools/tests/network.py --system-image build/test.ext2 --lua-stress
```

The BIOS test uses a snapshot of the default 32 GiB QCOW2 data image,
a temporary loopback HTTP server and the guest debug console. With Lua
ping installed it checks both gateways, combined flags, quiet mode,
deadlines, invalid size and Ctrl-C. `--lua-stress` requires the extra
`stress.lua` file and luac. Add `--live` to send one public echo each to
Google, DuckDuckGo, Bing and Hugging Face. Without that flag, all probes
stay local. The default system image can be tested with
`python tools/tests/network.py`.

### USB storage

Create a fresh USB image with the commands in [USB 2.0 storage](#usb-20-storage).
Boot it with `--usb-image` on either BIOS or UEFI. Run these commands
at the DDOS prompt.

```text
mkdir E:/smoke
write E:/smoke/check.txt DDOS storage check
ren E:/smoke/check.txt E:/smoke/renamed.txt
ls E:/smoke
type E:/smoke/renamed.txt
del E:/smoke/renamed.txt
rmdir E:/smoke
ls E:/
```

The first listing should show `renamed.txt`. `TYPE` should print
`DDOS storage check`. The final listing should show an empty drive.

On UEFI, enter `NANOWM`, open **File Manager** from the DDOS menu, and
select **E:** to check that the desktop can browse the same disk. To
check copying, create a file on the USB image, select it, choose Copy,
open a writable destination on **D:**, and choose Paste. Use a new
filename so the destination is available.

## Component provenance

| Component | Origin and DDOS changes |
| --- | --- |
| DOS shell, COM/MZ loader, and INT 21h file calls | DDOS C/NASM implementation of a subset of DOS conventions, using the published [Microsoft MS-DOS 4.0 source](https://github.com/microsoft/MS-DOS/tree/main/v4.0) as a local reference. The drive-letter paths, DOS command names, PSP, and interrupt conventions come from DOS. |
| BIOS boot sector and UEFI boot application | DDOS boot code. BIOS loads the flat kernel from reserved FAT12 sectors. The UEFI application uses the firmware GOP interface, then hands off to the 32-bit kernel. [UEFI specifications](https://uefi.org/specifications). |
| Kernel, processes, VFS, and system image builder | DDOS implementations in C, NASM, and Python. FAT12, ATA PIO, ext2, and static ELF32 use their underlying formats and interfaces. DDOS combines drive letters with POSIX absolute paths. |
| Block layer and USB 2.0 storage | DDOS sector interface and DOS-style drive routing. The EHCI controller and USB mass-storage implementation were written for DDOS with FreeBSD's [EHCI driver](https://github.com/freebsd/freebsd-src/blob/main/sys/dev/usb/controller/ehci.c) and [umass driver](https://cgit.freebsd.org/src/tree/sys/dev/usb/storage/umass.c) as references. The interfaces follow Intel's [EHCI specification](https://www.intel.com/content/www/us/en/products/docs/io/universal-serial-bus/ehci-specification.html) and USB-IF's [Bulk-Only Transport specification](https://www.usb.org/document-library/mass-storage-bulk-only-10). |
| PS/2, framebuffer, and guest power | DDOS drivers and QEMU integration. The PS/2 packet handling was informed by [Linux psmouse](https://github.com/torvalds/linux/blob/master/drivers/input/mouse/psmouse-base.c) and [FreeBSD psm](https://github.com/freebsd/freebsd-src/blob/main/sys/dev/atkbdc/psm.c). The QEMU launcher uses [firmware configuration](https://www.qemu.org/docs/master/specs/fw_cfg.html), and guest shutdown uses [QEMU's PIIX4 ACPI controller](https://github.com/qemu/qemu/blob/master/hw/acpi/piix4.c). |
| Ethernet, DNS, ICMP and HTTP | EDOS NE2000 and protocol implementation with a [NetBSD-derived checksum](edos/kernel/io/checksum.h). The Lua client follows the [BusyBox ping interface](https://github.com/mirror/busybox/blob/master/networking/ping.c). |
| Lua | [Lua 5.5.1](https://www.lua.org/ftp/) with DDOS console input, search paths and a statically linked networking module. |
| Native ABI, pipes, and local sockets | DDOS runtime with a subset of the Linux i386 syscall ABI for musl. The named-pipe namespace follows Windows naming and the interface split was informed by [Wine](https://github.com/wine-mirror/wine/blob/master/server/named_pipe.c). DDOS implements its own queues and local socket adapter. |
| doas | DDOS-native console client and kernel disk authorization. The command name follows [OpenBSD doas](https://man.openbsd.org/doas.1). |
| C libraries | The small freestanding library in `ddos/sdk/` is DDOS code. The optional static libc is [upstream musl](https://git.musl-libc.org/git/musl/) with a local i386 TLS selector adjustment for Ring 2. |
| BusyBox and runit | Upstream [BusyBox](https://busybox.net/) supplies Hush and its configured applets. Upstream [runit](https://github.com/g-pape/runit) is cross-built by DDOS. The applet configuration, stage scripts, shell service, and image integration are local. |
| Frame presentation | DDOS shadow-buffer and changed-rectangle copy for GOP, guided by [Linux DRM damage handling](https://github.com/torvalds/linux/blob/master/drivers/gpu/drm/drm_plane.c) and [FreeBSD's EFI framebuffer console](https://github.com/freebsd/freebsd-src/blob/main/sys/dev/vt/hw/efifb/efifb.c). |
| Graphics server and window manager | [Microwindows](https://github.com/ghaerr/microwindows) supplies Nano-X and the floating NanoWM. DDOS provides its input adapters, build configuration, desktop startup, and blue window colors. |
| App menu, taskbar, Calculator, Settings, Task Manager, File Manager, Notepad, Calendar, Clock, Snake, and icons | Original DDOS desktop components. File Manager uses familiar Explorer-style interactions, Notepad follows plain-text editor conventions, and Snake uses the classic grid-based game rules. Their blue tonal palette uses [Material 3 color roles](https://m3.material.io/styles/color/the-color-system). The dark tint over a blurred screen snapshot adapts the [UX Pilot glassmorphism guide](https://uxpilot.ai/blogs/glassmorphism-ui) and [Apple HIG materials guidance](https://developer.apple.com/design/human-interface-guidelines/materials) to Nano-X drawing. |
| Desktop typeface and font loading | The bundled [Inter](https://github.com/rsms/inter) Regular is an ASCII subset installed as `B:/fonts/Inter.woff` under the [SIL Open Font License](system/fonts/Inter-OFL.txt). [FreeType](https://freetype.org/) provides OpenType and WOFF decoding through Nano-X under the [FreeType License](system/fonts/FreeType-FTL.txt). |
| Quick launcher | Original DDOS taskbar launcher inspired by [Rofi](https://github.com/davatorium/rofi), using Nano-X and native app launching. |
| Console typeface | [JetBrains Mono Regular](https://github.com/JetBrains/JetBrainsMono) is rasterized for the UEFI console under the [SIL Open Font License](system/fonts/JetBrainsMono-OFL.txt). |
| Toolchain and emulation | Python build and boot wrappers are DDOS code. Clang, LLD, NASM, QEMU, and EDK II/OVMF are external tools or firmware. |

The repository's [MIT license](LICENSE) covers the DDOS project files as
described there. The independent [MiniSkia renderer](ddos/graphics/miniskia/README.md)
uses [Apache 2.0](ddos/graphics/miniskia/LICENSE) for original work and retains
[Skia's BSD terms](ddos/graphics/miniskia/LICENSES/Skia.txt) for adapted portions.
Upstream projects retain their own licenses. Reference
checkouts in `.ref/` and generated binaries and images in `build/` are
excluded from Git.
