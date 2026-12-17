# 25. DOS loader and interrupt adapter

The DOS VM is a native process. A launcher role permits one `NtDosLoadProgram` call. The adapter verifies writable space for the 64 KiB memory image and initial register block. Subsequent interrupt calls operate on the recorded image.

## Load the program

The loader places the program segment prefix at the beginning of guest memory and starts COM code at offset `0100h`. The command-tail length lives at `80h` followed by bytes at `81h` and a carriage return.

For MZ files, `mz_load` checks header length, page counts, available memory, relocation table, entry point and initial stack. An invalid relocation must fail before the emulator executes code. A Windows PE file can also begin with MZ. That signature alone does not make it a supported DOS program.

## Follow a file call

For `INT 21h` function `3Fh`, BX selects the handle, CX gives the count and DS:DX identifies the destination. The adapter checks guest memory ranges before transferring bytes. Success clears carry and returns the count in AX. Failure sets carry and returns a DOS error. The native service itself has a separate return convention.

Console and termination functions can be handled directly by the emulator. Raw `INT 13h` access additionally requires a disk grant. See [a runnable COM example](../ddos/14-dos.md) and the [interrupt reference](11-services.md#dos-and-bios-compatibility).

## Source files

[`src/kernel/dos.c`](../../src/kernel/dos.c) · [`src/kernel/dos_files.c`](../../src/kernel/dos_files.c) · [`edos/abi/dos/services.c`](../../edos/abi/dos/services.c) · [`ddos/programs/dosvm.c`](../../ddos/programs/dosvm.c)

---

[← Disk authorization and doas](24-authorization.md) · [EDOS chapters](README.md) · [Continue to DDOS →](../ddos/README.md)
