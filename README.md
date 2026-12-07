# DDOS

DDOS (DOS Derived OS) is a 32-bit x86 operating system based on the
published MS-DOS 4.0 source. **EDOS (Extend DOS Kernel)** is its
modular monolithic kernel, written in C and NASM. **DDOS** assembles
EDOS with the shell, SDK, init, desktop, bundled tools, and the system
image. It boots through BIOS or x64 UEFI and runs DOS COM and MZ programs
in a protected emulator.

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
| `B:/` | Read-only ext2 system image at `build/system.ext2`, with `bin`, `etc`, and `tmp` directories. |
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
The shell accepts backslashes in existing DOS paths as well.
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

## Native C runtime

Run `RUN` in the DDOS shell to start the default C demo as Ring 2 code.
Build your own small program with `python build.py --app path/to/app.c`
and include `<ddos.h>`. The build links it with the startup code and
minimal C library in `ddos/sdk/` and installs it at `B:/bin/ddosapp`.

The `INT 80h` gateway dispatches EDOS native services and DOS emulator
calls before passing Linux i386 calls to the compatibility adapter. The
adapter uses the Linux i386 syscall numbers and register order.
`EAX` carries the number or result. Arguments are in `EBX`, `ECX`,
`EDX`, `ESI`, `EDI`, and `EBP`. Errors are negative errno values.
The C library covers file I/O, vector reads and writes, seek, heap and anonymous
memory mapping, TLS setup, and basic memory and string routines.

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

### Local pipes and Nano-X transport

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
├── edos/                     Kernel modules and public interfaces
│   ├── abi/
│   │   ├── native/           EDOS service dispatch
│   │   ├── dos/              DOS emulator services
│   │   └── linux_i386/       Linux syscall translation
│   ├── include/edos/         Public EDOS ABI headers
│   └── kernel/
│       ├── exec/             ELF loading and process startup
│       ├── io/               Descriptors, devices, pipes, and local sockets
│       ├── mm/               Task memory and user address validation
│       ├── security/         doas authorization
│       ├── startup/          Bootstrap desktop session
│       └── task/             Scheduling, task lifecycle, signals, and accounting
├── src/                      Firmware and other sources linked into EDOS
│   ├── arch/x86/             Protected mode, privilege transitions, and linker script
│   ├── boot/                 BIOS and UEFI loaders and handoff
│   ├── drivers/              Block I/O, ATA, EHCI USB storage, PS/2, and console font
│   ├── fs/                   VFS drive routing, FAT12, and ext2
│   ├── include/              Private kernel headers
│   └── kernel/               Bootstrap shell, console helpers, and DOS loader and file services
├── ddos/                     DDOS userland sources
│   ├── desktop/              Nano-X integration and desktop apps
│   ├── ports/                Bundled upstream software recipes and patches
│   ├── programs/             doas, dosvm, auto-part, and the native demo
│   └── sdk/                  C runtime, native libc, headers, and compatibility adapters
├── system/                   System disk configuration, runit scripts, and fonts
├── tools/                    Host build scripts, image builders, and runtime smoke test
├── site/                     Project website and component documentation
├── build.py                  Assemble the DDOS distribution
└── boot.py                   Launch DDOS in QEMU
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
described there. Upstream projects retain their own licenses. Reference
checkouts in `.ref/` and generated binaries and images in `build/` are
excluded from Git.
