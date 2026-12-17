# DDOS operating system guide

Build a distribution, run programs and follow their dependencies into EDOS. Examples use the repository root for host commands. Guest examples identify the DDOS or BusyBox shell. Start with a disposable data image for filesystem experiments.

[Documentation home](../README.md) · [Project README](../../README.md)

## Build and boot

1. [Build your first distribution](01-build.md) — Choose a full build, a focused set of ports or the base system.
2. [Boot modes and QEMU](02-boot.md) — Choose firmware, initial programs, memory and debug logging.
3. [Packaging the system and data images](03-images.md) — Add files to B, preserve D and understand what the launcher copies.

## Shell, files and software

4. [The DDOS command shell](04-shell.md) — Navigate drive letters, create files and distinguish native and DOS launchers.
5. [Persistent disks and USB](05-storage.md) — Create a disposable data image and verify a whole-device ext2 mount.
6. [Write a native C program](06-sdk.md) — Build a small Windows-style handle example and inspect its ELF image.
7. [Musl and the port build system](07-ports.md) — Understand pinned sources, target flags, static linking and cached artifacts.
8. [BusyBox and runit startup](08-runit.md) — Trace PID 1, the interactive shell and how a desktop returns.

## Network tools

9. [Testing the network in layers](09-network.md) — Distinguish Ethernet, routing, DNS, ICMP and application failures.
10. [Host Wi-Fi integration](10-wifi.md) — Select a saved profile, inspect the radio and understand activation scope.
11. [Lua and bytecode](11-lua.md) — Run a script, load the EDOS module and check the compiler inside the guest.
12. [Lua ping and ping6](12-ping.md) — Control message size, pacing, deadlines and packet accounting.
13. [HTTP and the Winsock-style SDK](13-http.md) — Fetch a local resource and interpret short reads, redirects and errors.

## DOS and disks

14. [DOS binaries and DOSVM](14-dos.md) — Assemble a COM file and trace its two DOS calls.
15. [Disk inspection and authorization](15-disks.md) — Identify physical devices and review the guards on partition writes.

## Desktop and applications

16. [Nano-X and NanoWM startup](16-desktop.md) — Bring up a graphical session and isolate a missing component.
17. [From a draw call to the screen](17-presentation.md) — Follow damage tracking and frame timing through a screen update.
18. [Launcher, shortcuts and input](18-launcher.md) — Trace keyboard and pointer events into application selection.
19. [Display settings and typography](19-settings.md) — Compare render modes, scaling and font sources.
20. [File Manager and Notepad](20-files.md) — Edit a file and follow the replacement and recovery paths.
21. [Calculator, Calendar, Clock and Snake](21-apps.md) — Exercise focus, keyboard handling, timers and the guest clock.

## Monitoring and customization

22. [Task Manager and htop](22-monitoring.md) — Interpret session scope, CPU time and mapped memory.
23. [Wallpaper and glass panels](23-wallpaper.md) — Trace image conversion, override priority and snapshot lifetime.

## Testing and integration

24. [Host and guest regression tests](24-testing.md) — Separate packaging errors from failures inside QEMU.
25. [Ship and verify a new program](25-packaging.md) — Combine three guest formats in one reproducible build.
