# 14. DOS binaries and DOSVM

Save this as `hello.asm`. A COM program starts at offset 100h after the program segment prefix. NASM needs that origin to calculate the address of `message`.

```asm
bits 16
org 0x100
mov dx, message
mov ah, 9
int 0x21
mov ax, 0x4c00
int 0x21
message db 'Hello from DOS',13,10,'$'
```

```sh
nasm -f bin hello.asm -o HELLO.COM
python build.py --dosvm --file HELLO.COM
python boot.py
```

At the DDOS prompt enter `DOS HELLO.COM`. Expect `Hello from DOS` followed by a fresh prompt. Function 09h prints through the byte before the dollar sign. Function 4Ch exits with the status in AL.

## Debug a port

If the prompt reports a missing file, check the packaged name in `B:/bin`. For garbled output, inspect DS:DX and the terminator. For programs using handles, check carry and AX after each call. Consult the [kernel interrupt path](../edos/25-dos.md) and [ext2 file calls](../../README.md#ext2-file-calls) before assuming a particular DOS service exists.

## Source files

[`ddos/programs/dosvm.c`](../../ddos/programs/dosvm.c) · [`ddos/ports/dosvm/build.sh`](../../ddos/ports/dosvm/build.sh) · [`src/kernel/dos.c`](../../src/kernel/dos.c) · [`src/kernel/dos_files.c`](../../src/kernel/dos_files.c) · [`edos/abi/dos/services.c`](../../edos/abi/dos/services.c)

---

[← HTTP and the Winsock-style SDK](13-http.md) · [DDOS chapters](README.md) · [Disk inspection and authorization →](15-disks.md)
