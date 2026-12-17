# 22. Task Manager and htop

In NanoWM, open Task Manager and then Calculator. Watch for a new process and compare mapped memory before and after closing Calculator. Firmware RAM describes the whole guest. The task arena measures reserved capacity for native programs. EDOS counts mapped pages per process and accounts for the larger desktop server when reporting arena capacity.

## Follow a terminal sample

Build with `--htop` and launch `HTOP` from DDOS or `htop` from a BusyBox shell. Use the shell that started the tasks you want to observe. Snapshots cover the current native session.

1. `NtGetProcessStatus` supplies the kernel snapshot to the SDK.
2. The BSD adapter translates records into a form the htop backend understands.
3. The machine and process-table code compute display values. The ncurses port renders them using the DDOS terminal description.

CPU usage reflects scheduled native execution in the guest. Host QEMU CPU usage also includes emulation and device work. Swap, load averages and priority controls are unavailable. For absent rows check session membership before changing the process-table adapter.

## Source files

[`ddos/desktop/system_apps.c`](../../ddos/desktop/system_apps.c) · [`ddos/sdk/process_status.c`](../../ddos/sdk/process_status.c) · [`ddos/sdk/compat/bsd_process.c`](../../ddos/sdk/compat/bsd_process.c) · [`ddos/ports/htop/DdosMachine.c`](../../ddos/ports/htop/DdosMachine.c) · [`ddos/ports/htop/DdosProcessTable.c`](../../ddos/ports/htop/DdosProcessTable.c) · [`ddos/ports/ncurses/ddos.terminfo`](../../ddos/ports/ncurses/ddos.terminfo) · [`edos/kernel/task/process.c`](../../edos/kernel/task/process.c)

---

[← Calculator, Calendar, Clock and Snake](21-apps.md) · [DDOS chapters](README.md) · [Wallpaper and glass panels →](23-wallpaper.md)
