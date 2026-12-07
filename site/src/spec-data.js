export const components = [
    {
        id: 'architecture', title: 'EDOS and DDOS', summary: 'EDOS is the modular monolithic kernel. DDOS is the operating system built around it.',
        flow: [
            'EDOS links the scheduler, address spaces, executable loader, filesystems, and drivers into a single kernel image per firmware target.',
            'The INT 80h gateway handles native EDOS and DOS services first. The Linux i386 adapter translates calls from musl and ported tools.',
            'DDOS packages the SDK, shell, runit, Nano-X desktop, bundled programs, and ext2 system disk.',
        ],
        fields: [['Kernel modules', 'edos/kernel and the existing firmware, architecture, driver, and filesystem code under src'], ['Public interface', 'edos/include/edos'], ['DDOS SDK and applications', 'ddos/sdk, ddos/programs, and ddos/desktop'], ['Storage refactor', 'Explicit VFS references and a shared disk-write authorization check are deferred.']],
        limits: 'The bootstrap DDOS shell and desktop startup code are linked into the kernel. A standalone EDOS diagnostic boot is future work.',
        sources: ['README.md#toolchain-and-source-layout', 'tools/build_edos.py', 'edos/kernel/task/scheduler.c', 'edos/kernel/task/session_storage.h', 'edos/abi/native/services.c', 'edos/abi/linux_i386/syscalls.c'],
    },
    {
        id: 'firmware', title: 'Firmware and boot', summary: 'BIOS and x64 UEFI reach the same 32-bit kernel through different loaders.',
        flow: [
            'BIOS reads the flat kernel from reserved sectors of the FAT12 boot image and switches the CPU to protected mode.',
            'The x64 UEFI loader selects a GOP framebuffer, reserves low memory, and hands off after ExitBootServices.',
            'The kernel mounts the volumes and opens the DDOS shell unless the launcher selected runit or the calculator.',
        ],
        fields: [['BIOS image', 'build/ddos.img'], ['UEFI entry', 'EFI/BOOT/BOOTX64.EFI'], ['CPU at kernel entry', '32-bit protected mode with paging initially off']],
        limits: 'The UEFI image is unsigned and requires x64 firmware. The BIOS real-mode bridge serves kernel firmware calls only.',
        sources: ['src/boot/bios/sector.asm', 'src/boot/uefi/loader.c', 'src/boot/uefi/entry.asm', 'src/kernel/shell.c'],
    },
    {
        id: 'memory', title: 'Memory and isolation', summary: 'Fixed QEMU RAM presets and private address spaces for native tasks.',
        flow: [
            'boot.py passes a fixed RAM size to QEMU. MEM reports the configured amount.',
            'The boot path reserves low memory for task images, executable staging, paging structures, and runtime metadata.',
            'Native execution switches to a private, non-PAE page directory. An interrupt or syscall returns control to Ring 0 through the shared entry area.',
        ],
        fields: [['Default and maximum', '4 GiB configured by default, with an 8 GiB preset'], ['Native capacity', 'Up to 24 tasks. Static images have 1.5 MiB windows, with 2 MiB for the desktop server.'], ['Privilege probes', 'RINGS checks Ring 1 I/O permissions and Ring 2 isolation.']],
        limits: 'The configured RAM is the VM allocation. Native tasks use a reserved low-memory arena, and the kernel does not allocate across the full 4 or 8 GiB.',
        sources: ['boot.py', 'src/arch/x86/domains.c', 'src/arch/x86/domain_entry.asm', 'src/include/x86_domains.h'],
    },
    {
        id: 'native-abi', title: 'Native processes and ABI', summary: 'Static ELF loading and preemptive scheduling with native and Linux i386 interfaces.',
        flow: [
            'The loader maps the ELF32 program segments, zeroes BSS, and supplies arguments, environment, and the auxiliary vector.',
            'Ring 1 and Ring 2 tasks call INT 80h. Native EDOS service numbers include process snapshots, desktop controls, and emulator calls. Linux i386 calls go through the compatibility adapter.',
            'PIT ticks rotate runnable tasks. Blocking console and pipe I/O yield until work is available.',
        ],
        fields: [['Call and result', 'EAX holds the syscall number and then the return value or negative errno.'], ['Arguments', 'EBX, ECX, EDX, ESI, EDI, EBP'], ['Process interfaces', 'fork, execve, wait4, exit, signals, brk, mmap2, and TLS']],
        limits: 'The ABI implements a subset of Linux i386. Dynamic linking, PIE, and preemption inside kernel syscalls are outside the current implementation.',
        sources: ['edos/kernel/task/scheduler.c', 'edos/kernel/exec/elf.c', 'edos/abi/native/services.c', 'edos/abi/linux_i386/syscalls.c', 'ddos/sdk/include/ddos.h', 'tools/tests/native_runtime.c'],
    },
    {
        id: 'dos-abi', title: 'DOS compatibility', summary: 'COM and MZ EXE programs use the Ring 2 DOS emulator on BIOS and UEFI.',
        flow: [
            'The shell looks for COM and MZ executables on the system volume and prepares a PSP with the DOS command tail.',
            'A COM program starts at offset 0100h. The MZ loader applies relocations and initializes the entry point and stack from the header.',
            'The emulator interprets guest instructions. Supported INT 21h calls route file operations to DDOS ext2.',
        ],
        fields: [['Exit', 'INT 20h or INT 21h with AH=4Ch'], ['Console text', 'INT 21h AH=02h writes a character. AH=09h writes a dollar-terminated string.'], ['File results', 'Carry clear means success. Carry set places a DOS error code in AX.']],
        limits: 'The DOS arena is 64 KiB. Direct hardware I/O is blocked. A DOAS grant can authorize BIOS disk transfers to one unmounted disk.',
        sources: ['src/kernel/dos.c', 'src/kernel/dos_files.c', 'ddos/programs/dosvm.c', 'README.md#dos-programs'],
    },
    {
        id: 'storage', title: 'Storage and filesystems', summary: 'Drive routing, a 32 GiB persistent ext2 disk, and optional USB storage.',
        flow: [
            'The VFS resolves drive-qualified paths, native absolute paths, and virtual devices before calling the filesystem.',
            'The ext2 writer allocates blocks and inodes across groups, updates metadata, and flushes writes to the block device.',
            'ATA PIO or USB mass storage transfers sectors. QEMU handles the QCOW2 container on the host, so DDOS sees a sector device.',
        ],
        fields: [['A: and B:', 'FAT12 boot media and a read-only ext2 system volume'], ['C:', 'Reserved for swap'], ['D:', 'Persistent ext2 data, in a 32 GiB QCOW2 image by default'], ['E:', 'Optional USB 2.0 ext2 disk detected at boot'], ['Write limit', '64 MiB logical file size on writable DDOS ext2 volumes']],
        limits: 'Compatible external ext2 layouts mount read-only. USB supports a directly connected EHCI mass-storage device with 512-byte sectors. Partitions, hubs, and hotplug are pending.',
        sources: ['src/fs/vfs.c', 'src/fs/ext2/write.c', 'src/drivers/ata.c', 'src/drivers/usb-storage.c', 'tools/disk_image.py'],
    },
    {
        id: 'doas', title: 'Disk administration and doas', summary: 'Local console authorization grants one tool access to one unmounted disk.',
        flow: [
            'Ring 0 runs the kernel and built-in drivers. Ordinary applications run in Ring 2.',
            'DOAS can launch cfdisk and auto-part in Ring 1 with a grant for the selected disk. A DOS VM enters Ring 1 on its first valid authorized disk transfer.',
            'The system disk and mounted volumes are protected. DDOS accepts Windows-style physical disk names and /dev/sd aliases.',
        ],
        fields: [['Edit a USB disk', 'DOAS CFDISK /dev/sdc'], ['Partition an empty disk', 'DOAS AUTO-PART /dev/sdc'], ['DOS disk tools', 'DOAS DOS DISKTOOL.EXE /dev/sdc']],
        limits: 'Authorization begins at the local DDOS console. DDOS mounts whole-disk ext2 volumes.',
        sources: ['ddos/programs/doas.c', 'edos/kernel/security/doas.c', 'README.md#doas'],
    },
    {
        id: 'console-tools', title: 'Native console tools', summary: 'Lua for scripting and htop for native process monitoring.',
        flow: [
            'Lua and luac run as static musl executables for source scripts and bytecode.',
            'htop reads the DDOS task snapshot through native libc and a BSD-style compatibility layer based on the FreeBSD snapshot model.',
            'The monitor updates CPU usage, native memory, process state, and execution layer for tasks in the current session.',
        ],
        fields: [['Lua prompt', 'LUA'], ['Compile Lua bytecode', 'LUAC -o D:/demo.luac D:/demo.lua'], ['Process monitor', 'HTOP or htop at the BusyBox prompt']],
        limits: 'htop reports the reserved native task arena. Swap, load averages, and priority controls are unavailable.',
        sources: ['ddos/ports/lua/build.sh', 'ddos/ports/htop/build.sh', 'ddos/sdk/process_status.c', 'ddos/sdk/compat/bsd_process.c', 'README.md#htop'],
    },
    {
        id: 'devices-ipc', title: 'Devices and IPC', summary: 'Native file descriptors connect programs to input, display, pipes, and local sockets.',
        flow: [
            'A native open call resolves /dev paths to kernel nodes. Console and PS/2 input are exposed through descriptors.',
            'Pipe endpoints queue bytes, while poll or select lets a task wait for input or space.',
            'Nano-X listens on a local stream socket. Its client connections use the kernel’s pipe queues.',
        ],
        fields: [['Console', '/dev/console and /dev/tty'], ['Pointing device', '/dev/mouse0, with three-byte PS/2 reports'], ['Graphics', '/dev/fb0 on UEFI when the GOP mode fits the framebuffer mapping'], ['Transport', 'Unnamed pipes, Windows-style named pipes, and local AF_UNIX stream sockets']],
        limits: 'The native socket interface covers local streams. The supported GOP framebuffer mapping is limited to 8 MiB.',
        sources: ['edos/kernel/io/devices.c', 'src/drivers/ps2.c', 'src/arch/x86/domains.c', 'ddos/desktop/mouse.c'],
    },
    {
        id: 'runit', title: 'Init and the console', summary: 'An optional runit PID 1 session with a respawning BusyBox shell.',
        flow: [
            'boot.py --runit selects the UEFI init session. The DDOS shell’s RUNIT command can also start it.',
            'Runit runs its numbered stage scripts. Stage 2 starts a BusyBox shell and restarts it after exit.',
            'The desktop command starts Nano-X, NanoWM, and the taskbar. Esc tears down the desktop and resumes the same shell.',
        ],
        fields: [['Initial process', '/bin/runit, PID 1'], ['Stage scripts', '/etc/runit/1, /etc/runit/2, /etc/runit/3'], ['Shell directory', 'D:/ when available'], ['Desktop entry', 'desktop at the BusyBox prompt']],
        limits: 'General runsvdir supervision, full terminal job control, and runit guest shutdown are pending.',
        sources: ['system/etc/runit/2', 'edos/kernel/task/session.c', 'ddos/desktop/desktop.c'],
    },
    {
        id: 'graphics', title: 'Graphics and desktop UI', summary: 'Nano-X draws the desktop, NanoWM manages windows, and DDOS presents frames through GOP.',
        flow: [
            'The kernel starts Nano-X, waits for its local listener, then starts NanoWM and the taskbar.',
            'The renderer draws into a shadow buffer and marks changed rectangles for presentation to the GOP framebuffer.',
            'The taskbar opens the searchable menu and quick launcher. FreeType draws antialiased Inter for the desktop, and the UEFI console uses an antialiased JetBrains Mono raster.',
        ],
        fields: [['Launch', 'NANOWM at the DDOS prompt or desktop under runit'], ['Quick launcher', 'Win/Cmd+R or F3'], ['Render modes', 'Auto, software, and SSE2 framebuffer copies when supported'], ['Appearance', '75–125% app scaling, custom OpenType or WOFF fonts, and frosted panels']],
        limits: 'Rendering uses the CPU. The scale setting changes app content, taskbar, and shortcuts. GOP resolution and NanoWM title-bar height are independent of that setting.',
        sources: ['edos/kernel/startup/desktop.c', 'ddos/desktop/taskbar.c', 'ddos/desktop/present.c', 'ddos/desktop/desk_ui.h', 'src/boot/uefi/platform.c'],
    },
    {
        id: 'apps', title: 'Native desktop apps', summary: 'The desktop ships utilities for everyday tasks and a wraparound Snake game.',
        flow: [
            'The taskbar resolves a launcher entry to a native executable under /bin or raises its open window.',
            'Apps use Nano-X windows and input events. Shared appearance changes propagate through the DDOS desktop interface.',
        ],
        fields: [['Calculator', 'Basic arithmetic with keyboard and mouse input. F2 opens it.'], ['Calendar and Clock', 'The guest RTC drives a browsable UTC calendar and a clock that refreshes every second.'], ['File Manager', 'Browse system, data, and USB drives. Copy, rename, delete, and create entries where writable.'], ['Notepad', 'Edit ASCII documents up to 32 KiB, accepting LF and CRLF and saving LF.'], ['Settings and Task Manager', 'Configure appearance and inspect the guest’s hardware, rendering mode, and mapped task memory.'], ['Snake', 'Arrow keys or WASD, edge wraparound, and a session best score.']],
        sources: ['ddos/desktop/calculator.c', 'ddos/desktop/calendar.c', 'ddos/desktop/file_manager.c', 'ddos/desktop/notepad.c', 'ddos/desktop/system_apps.c', 'ddos/desktop/snake.c'],
    },
    {
        id: 'build', title: 'Build and image formats', summary: 'Host tooling assembles the kernel, boot files, system volume, and persistent data image.',
        flow: [
            'setup-references.sh restores pinned source checkouts, and the build scripts cross-compile musl and the bundled userland.',
            'The EDOS build creates the BIOS and UEFI boot artifacts and their link maps. build.py also compiles the DDOS native apps and packages the system ext2 image.',
            'The data formatter writes sparse ext2 metadata. qemu-img wraps it in QCOW2 by default. boot.py attaches the selected data disk and a temporary copy of the system volume.',
        ],
        fields: [['EDOS build', 'python -m tools.build_edos'], ['Full DDOS build', 'python build.py --desktop'], ['UEFI and 8 GiB', 'python boot.py --uefi --ram-gib 8'], ['Raw alternative', 'Use --data-format raw with build.py and boot.py.'], ['Verify in the guest', 'MEM and DISKS']],
        limits: 'New data images range from 1 through 32 GiB. Rebuilds preserve existing data images.',
        sources: ['tools/build_edos.py', 'build.py', 'boot.py', 'tools/setup-references.sh', 'tools/mkext2.py', 'tools/disk_image.py'],
    },
]
