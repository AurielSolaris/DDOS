# EDOS kernel guide

Follow the 32-bit kernel from its firmware entry to a running task. Each chapter pairs a code path with a diagnostic or worked example. For the numeric ABI reference use the [syscall map](11-services.md#syscall-map).

[Documentation home](../README.md) · [Project README](../../README.md)

## Architecture and firmware

1. [What runs in EDOS](01-overview.md) — Trace a command across firmware, the console, user code and the kernel.
2. [Building and linking the kernel](02-kernel-build.md) — Inspect the two kernel maps and diagnose layout failures.
3. [BIOS boot and FAT12](03-bios.md) — Follow the boot sector from the reset environment to protected mode.
4. [UEFI and the graphics handoff](04-uefi.md) — Understand memory allocation, GOP selection and the transition out of long mode.
5. [Privilege domains and trap entry](05-domains.md) — Identify which code executes at each ring and what crosses the boundary.

## Native execution

6. [ELF loading and interpreter scripts](06-images.md) — Check executable headers, argument limits, shebang handling and stack size.
7. [Task memory, heap and mappings](07-memory.md) — Check user pointers, page permissions and arena capacity.
8. [Sessions, processes and descriptors](08-sessions.md) — Follow a native launch through fork, exec, wait and cleanup.
9. [Scheduling, timers and waits](09-scheduling.md) — Distinguish a blocked service, a timer interrupt and a successful return.
10. [Signal delivery and interrupted calls](10-signals.md) — Trace pending bits, handler entry and register restoration.
11. [Native services and Linux compatibility](11-services.md) — Trace an INT 80h call from an SDK name or a Linux number to the same service.

## I/O and filesystems

12. [Handles and device I/O](12-handles.md) — Follow an open file from a task slot to a driver and back.
13. [Pipes and local sockets](13-ipc.md) — Understand duplex queues, named pipe rules and the Nano-X listener.
14. [Volumes, path resolution and FAT12](14-vfs.md) — Predict which volume receives a native, shell or DOS path.
15. [Block devices and ATA PIO](15-block.md) — Translate a sector request into bounded controller operations.
16. [Ext2 lookup and mutation](16-ext2.md) — Distinguish a valid readable volume from a writable DDOS layout.
17. [EHCI and USB mass storage](17-usb.md) — Separate controller discovery, bulk transport and ext2 mounting.

## Input, networking and display

18. [Console, keyboard and mouse](18-console.md) — Trace firmware text, PS/2 input and native terminal behavior.
19. [Ethernet, ARP and DNS](19-ethernet.md) — Follow a hostname from an A or AAAA question to the address cache.
20. [ICMP and IPv6 neighbor discovery](20-echo.md) — Follow an echo request, match its reply and interpret timing.
21. [TCP streams and the HTTP client](21-tcp.md) — Trace a blocking connect, short write, read and final close.
22. [Framebuffer mapping and presentation](22-graphics.md) — Check GOP size, mapping permissions and changed rectangles.
23. [Desktop startup and ownership](23-desktop.md) — Follow the server readiness check, manager launch and return to the shell.

## Authorization and compatibility

24. [Disk authorization and doas](24-authorization.md) — Trace one console grant through image replacement and disk checks.
25. [DOS loader and interrupt adapter](25-dos.md) — Translate COM and MZ programs into a bounded emulation session.
