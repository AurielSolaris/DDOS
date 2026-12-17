# 11. Native services and Linux compatibility

The [syscall map](#syscall-map) is the complete number reference. This chapter follows a single write. The executable selects the interface by the value placed in EAX.

| Register | SDK write | Linux i386 write |
| --- | --- | --- |
| EAX | `NtWriteFile`, `0x5003` | `4` |
| EBX | Handle | Descriptor |
| ECX | User buffer | User buffer |
| EDX | Byte count | Byte count |

ESI, EDI and EBP carry further arguments when needed. Results return in EAX. Negative values represent errors at the trap boundary. The SDK and musl wrap those values according to their public interfaces.

## Follow the implementation

`EdosServiceNumber` translates numbers below `0x4000` through the i386 table. The gateway handles dedicated services directly and forwards general operations to `NtDispatchService`. Both write forms reach `io_write`. The saved trap number remains available for restart handling.

## Adding a service

Assign a stable unused ID in the public header. Validate each user span before accessing it, including output buffers. Add the handler, update the map and define a Linux translation only when the operation has a supported equivalent. Exit and restart need separate scheduler checks.

```sh
python tools/tests/syscall_map.py
```

This verifies dispatch coverage, aliases and documented numbers. Exercise the behavior in a guest too. A correct number can still select code with the wrong argument layout.

## Syscall map

[Native services](#native-services) · [Linux i386 migration order](#linux-i386-compatibility) · [Multiplexed operations](#multiplexed-operations) · [DOS and BIOS](#dos-and-bios-compatibility)

[EDOS service IDs](../../edos/include/edos/services.h) define 89 native services.
The [Linux i386 translation table](../../edos/abi/linux_i386/syscalls.c) maps
71 Linux numbers to their native equivalents. The original 15 EDOS IDs and
their old names remain available. Wi-Fi adds one more service.

The [CRT](../../ddos/sdk/crt.asm) exposes `NtCall` and the older `ddos_syscall`
alias. Pass the service number in EAX and arguments in EBX, ECX, EDX, ESI,
EDI and EBP through INT 80h. The [gateway](../../edos/abi/native/services.c)
translates low numbers without changing saved EAX. Native callers use
the Nt identifiers directly. Both paths reach the [same implementations](../../edos/abi/native/dispatch.c).
The scheduler recognizes both exit and restart conventions. Unknown calls
return -ENOSYS.

The Windows-style service names describe EDOS operations. The ABI retains
the existing register order, negative errors, 32-bit handles, flags and
shared record layouts including stat, signals, time and socket addresses.
This allows existing musl and DOS programs to run unchanged. It does not
provide Windows binary compatibility.

### Native services

The stage column ranks caller migration risk from low to high. Desktop
font, renderer and scale operations support both query and update.

| Stage | EAX | Compatibility constant | Native service |
|---|---|---|---|
| 1 | 0x444f | DDOS_GET_STATUS | NtGetDesktopStatus |
| 1 | 0x4453 | DDOS_GET_GRAPHICS | NtGetGraphicsStatus |
| 1 | 0x4459 | DDOS_GET_PROCESS_STATUS | NtGetProcessStatus |
| 2 | 0x445a | EDOS_WSA_SOCKET | NtWSASocketA |
| 2 | 0x445b | EDOS_WSA_CONNECT | NtWSAConnect |
| 2 | 0x445c | EDOS_ICMP_SEND_ECHO | NtIcmpSendEcho |
| 2 | 0x445e | EDOS_WLAN_CONTROL | NtWlanControl |
| 2 | 0x445f | EDOS_ICMP_ECHO | NtIcmpEcho |
| 2 | 0x4460 | EDOS_DNS_QUERY_AAAA | NtDnsQueryAAAA |
| 2 | 0x445d | EDOS_DNS_QUERY_A | NtDnsQueryA |
| 3 | 0x4451 | DDOS_UI_SCALE | NtDesktopScale |
| 3 | 0x4452 | DDOS_UI_FONT | NtDesktopFont |
| 3 | 0x4454 | DDOS_UI_RENDER | NtDesktopRenderer |
| 3 | 0x4455 | DDOS_DESKTOP_START | NtStartDesktop |
| 4 | 0x4450 | DDOS_DESKTOP_POWER | NtExitWindowsEx |
| 4 | 0x4457 | DDOS_DOS_LOAD | NtDosLoadProgram |
| 4 | 0x4458 | DDOS_DOS_CALL | NtDosInterrupt |
| 4 | 0x4456 | DDOS_DOAS_EXEC | NtExecuteAuthorizedDiskTool |

### Linux i386 compatibility

The tables preserve the migration risk order for future changes to wrappers
and structures. Read across a row to find the Linux number, implementation
and corresponding native ID. Use the last two columns for new EDOS code.
The compact IPv4 API uses host-order integers. The general socket services
below take address structures and also support local IPC.

#### 1. Read-only queries

Check identifiers, time units, missing paths and short output buffers. The current thread ID equals the process ID.

| i386 EAX | Linux name | Handler or field | Native service | EDOS EAX |
|---|---|---|---|---|
| 20 | `getpid` | `pid` | `NtGetCurrentProcessId` | 0x5009 |
| 64 | `getppid` | `parent` | `NtGetParentProcessId` | 0x5015 |
| 65 | `getpgrp` | `group` | `NtGetProcessGroupId` | 0x5016 |
| 147 | `getsid` | `session` | `NtGetSessionId` | 0x5024 |
| 224 | `gettid` | `pid` | `NtGetCurrentThreadId` | 0x5031 |
| 183 | `getcwd` | `current_directory` | `NtGetCurrentDirectoryA` | 0x502a |
| 78 | `gettimeofday` | `clock_time` | `NtGetTimeOfDay` | 0x5018 |
| 265 | `clock_gettime` | `clock_time` | `NtQueryClock32` | 0x5036 |
| 403 | `clock_gettime64` | `clock_time` | `NtQueryClock64` | 0x5045 |
| 195 | `stat64` | `by_path` | `NtGetFileAttributesExA` | 0x502c |
| 196 | `lstat64` | `by_path` | `NtGetLinkAttributesA` | 0x502d |
| 197 | `fstat64` | `store_stat` | `NtGetFileInformationByHandle` | 0x502e |
| 300 | `fstatat64` | `by_path` | `NtGetFileAttributesAtA` | 0x503b |

#### 2. Paths and file operations

Use a disposable volume to check failure cases, offsets and directory enumeration. Preserve AT_FDCWD restrictions, output layouts and the rename flags.

| i386 EAX | Linux name | Handler or field | Native service | EDOS EAX |
|---|---|---|---|---|
| 12 | `chdir` | `by_path` | `NtSetCurrentDirectoryA` | 0x5008 |
| 39 | `mkdir` | `make_directory` | `NtCreateDirectoryA` | 0x500c |
| 296 | `mkdirat` | `make_directory` | `NtCreateDirectoryAtA` | 0x503a |
| 40 | `rmdir` | `change_entry` | `NtRemoveDirectoryA` | 0x500d |
| 10 | `unlink` | `change_entry` | `NtDeleteFileA` | 0x5006 |
| 301 | `unlinkat` | `change_entry` | `NtDeleteEntryAtA` | 0x503c |
| 38 | `rename` | `change_entry` | `NtMoveFileA` | 0x500b |
| 302 | `renameat` | `change_entry` | `NtMoveFileAtA` | 0x503d |
| 353 | `renameat2` | `change_entry` | `NtMoveFileAtExA` | 0x503f |
| 220 | `getdents64` | `directory_entries` | `NtQueryDirectoryEntries` | 0x502f |
| 118 | `fsync` | `flush_file` | `NtFlushFileBuffers` | 0x501c |
| 148 | `fdatasync` | `flush_file` | `NtFlushFileData` | 0x5025 |
| 143 | `flock` | `lock_file` | `NtLockFileEx` | 0x5021 |
| 140 | `_llseek` | `seek` | `NtSetFilePointerEx` | 0x501f |

#### 3. Shared handles, devices and waits

Exercise inherited handles, close-on-exec, pipe EOF, the Nano-X local socket, TCP and timeout behavior. Preserve the differing 32-bit and 64-bit time layouts.

| i386 EAX | Linux name | Handler or field | Native service | EDOS EAX |
|---|---|---|---|---|
| 41 | `dup` | `duplicate_fd` | `NtDuplicateHandle` | 0x500e |
| 63 | `dup2` | `duplicate_fd` | `NtDuplicateHandleTo` | 0x5014 |
| 42 | `pipe` | `make_pipe` | `NtCreatePipe` | 0x500f |
| 331 | `pipe2` | `make_pipe` | `NtCreatePipeEx` | 0x503e |
| 55 | `fcntl` | `file_control` | `NtControlHandle` | 0x5012 |
| 221 | `fcntl64` | `file_control` | `NtControlHandle64` | 0x5030 |
| 54 | `ioctl` | `device_ioctl` | `NtDeviceIoControl` | 0x5011 |
| 359 | `socket` | `NtSocketOperation` | `NtCreateSocket` | 0x5040 |
| 361 | `bind` | `NtSocketOperation` | `NtWSABind` | 0x5041 |
| 362 | `connect` | `NtSocketOperation` | `NtConnectSocket` | 0x5042 |
| 363 | `listen` | `NtSocketOperation` | `NtWSAListen` | 0x5043 |
| 364 | `accept4` | `NtSocketOperation` | `NtWSAAcceptEx` | 0x5044 |
| 102 | `socketcall` | `linux_socketcall` | `NtDispatchSocketCall` | 0x501a |
| 142 | `_newselect` | `select_files` | `NtWaitForHandleSets` | 0x5020 |
| 168 | `poll` | `poll_files` | `NtPollHandles` | 0x5027 |
| 162 | `nanosleep` | `sleep_task` | `NtSleepRelative` | 0x5026 |
| 267 | `clock_nanosleep` | `sleep_task` | `NtSleepUntil32` | 0x5037 |
| 407 | `clock_nanosleep_time64` | `sleep_task` | `NtSleepUntil64` | 0x5046 |

#### 4. Core I/O, scheduling and process state

Boot the desktop and run pipelines, signal handlers and child waits. The restart path checks numbers 3, 4, 114 and 146 and rewinds INT 80h. Preserve partial transfer counts and negative errors.

| i386 EAX | Linux name | Handler or field | Native service | EDOS EAX |
|---|---|---|---|---|
| 5 | `open` | `file_open` | `NtOpenFileA` | 0x5004 |
| 295 | `openat` | `file_open` | `NtOpenFileAtA` | 0x5039 |
| 6 | `close` | `close_fd` | `NtCloseHandle` | 0x5005 |
| 145 | `readv` | `io_read` | `NtReadFileScatter` | 0x5022 |
| 146 | `writev` | `io_write` | `NtWriteFileGather` | 0x5023 |
| 3 | `read` | `io_read` | `NtReadFile` | 0x5002 |
| 4 | `write` | `io_write` | `NtWriteFile` | 0x5003 |
| 57 | `setpgid` | `group` | `NtSetProcessGroupId` | 0x5013 |
| 66 | `setsid` | `session` | `NtCreateSession` | 0x5017 |
| 37 | `kill` | `signal_send` | `NtSendProcessSignal` | 0x500a |
| 238 | `tkill` | `signal_send` | `NtSendThreadSignal` | 0x5032 |
| 270 | `tgkill` | `signal_send` | `NtSendGroupThreadSignal` | 0x5038 |
| 174 | `rt_sigaction` | `signal_action` | `NtSetSignalAction` | 0x5028 |
| 175 | `rt_sigprocmask` | `signal_mask` | `NtSetSignalMask` | 0x5029 |
| 119 | `sigreturn` | `signal_return` | `NtReturnFromSignal` | 0x501d |
| 114 | `wait4` | `wait_child` | `NtWaitForChildProcess` | 0x501b |

#### 5. Loader, memory, TLS and termination

Test original binaries and rebuilt SDK programs from cold boot. Preserve TLS slot 11, heap return values, mapping units, child state, disk grants and DOS restrictions. Fork and image replacement are distinct operations. Keep the CRT exit instruction and scheduler exit checks synchronized.

| i386 EAX | Linux name | Handler or field | Native service | EDOS EAX |
|---|---|---|---|---|
| 45 | `brk` | `set_brk` | `NtSetProgramBreak` | 0x5010 |
| 192 | `mmap2` | `mmap2` | `NtMapViewOfFilePages` | 0x502b |
| 91 | `munmap` | `unmap_pages` | `NtUnmapViewOfFile` | 0x5019 |
| 125 | `mprotect` | `protect_pages` | `NtVirtualProtect` | 0x501e |
| 243 | `set_thread_area` | `TLS` | `NtSetThreadArea` | 0x5033 |
| 258 | `set_tid_address` | `tid_address` | `NtSetThreadIdAddress` | 0x5035 |
| 2 | `fork` | `fork_task` | `NtCloneProcess` | 0x5001 |
| 11 | `execve` | `exec_image` | `NtReplaceProcessImageA` | 0x5007 |
| 1 | `exit` | `NtIsExit` | `NtExitThread` | 0x5000 |
| 252 | `exit_group` | `NtIsExit` | `NtExitProcess` | 0x5034 |

### Multiplexed operations

Keep these selectors under their parent calls. They occupy separate number spaces.

* Socketcall 102 supports 1 socket, 2 bind, 3 connect, 4 listen, 5 accept
  and 18 accept4. Only socket and connect support IPv4. Local sockets keep
  the existing IPC implementation. The TCP SDK uses NtReadFile, NtWriteFile and NtCloseHandle through
  WSARecv, WSASend and closesocket.
* Fcntl 55 and 221 share 0 duplicate, 1/2 get/set descriptor flags, 3/4
  get/set file flags and 1030 duplicate with close-on-exec.
* Ioctl 54 takes its request in ECX. [Device dispatch](../../edos/kernel/io/devices.c)
  covers console mode 0x5401–0x5404, window size 0x5413, framebuffer
  information 0x4600 and 0x4602, DDOS_FB_PRESENT 0x4644, disk lengths
  0x7405c, 0x80041272 and 0x1260, and sector sizes 0x1268 and 0x127b.

### DOS and BIOS compatibility

Leave the guest interrupt numbers intact. These existing DOS operations
can share internal helpers after the native migration. Preserve segment
validation, carry flags and DOS errors. Numbers below are hexadecimal AH
values except for INT 20h.

| Interrupt | Guest operations | Implementation |
|---|---|---|
| 20h | Exit | [DOS VM](../../ddos/programs/dosvm.c) |
| 21h | 00 exit, 02 character, 09 string, 30 version, 4C exit with status | DOS VM |
| 21h | 39 create directory, 3B change directory, 3C create, 3D open, 3E close, 3F read, 40 write, 42 seek, 43 get attributes, 45 duplicate, 46 force duplicate, 5B create new, 68 validate handle for commit | [DOS files](../../src/kernel/dos_files.c) |
| 10h and 16h | 0E teletype output and 00 keyboard input respectively | DOS VM |
| 13h | 00 reset, 02 read, 03 write, 08 geometry, 41 extensions check, 42 extended read, 43 extended write | [Authorized disk service](../../edos/abi/dos/services.c) |

Run `python tools/tests/syscall_map.py` after dispatcher changes to check coverage.

## Source files

[`edos/include/edos/services.h`](../../edos/include/edos/services.h) · [`edos/abi/native/services.c`](../../edos/abi/native/services.c) · [`edos/abi/native/dispatch.c`](../../edos/abi/native/dispatch.c) · [`edos/abi/linux_i386/syscalls.c`](../../edos/abi/linux_i386/syscalls.c)

---

[← Signal delivery and interrupted calls](10-signals.md) · [EDOS chapters](README.md) · [Handles and device I/O →](12-handles.md)
