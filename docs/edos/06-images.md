# 6. ELF loading and interpreter scripts

Inspect two programs from a Lua build.

```sh
llvm-readelf -h -l build/DDOSAPP.ELF
llvm-readelf -h -l build/lua
```

Both must be little-endian ELF32 executables for i386. `native_load_elf` accepts 1–64 program headers, rejects dynamic and interpreter segments, and requires the entry point inside file-backed executable bytes. Each load segment must fit its file and memory bounds. The loader checks alignment before committing staged bytes.

## Two layouts

| Layout | Recognition | Stack |
| --- | --- | --- |
| Compact SDK | Base zero, last loaded byte within the first two pages | One 4 KiB page in an eight-page image |
| Normal static ELF | Larger or relocated image within task capacity | Sixteen 4 KiB pages |

Large automatic arrays can exhaust the compact stack. The HTTP and Wi-Fi commands share a static buffer because their two operations never run together.

## Follow a script

`exec_image` checks executable permission, reads the first chunk and recognizes `#!`. The interpreter must be an absolute path with no extra interpreter options. EDOS inserts the interpreter and script names ahead of the original arguments and loads that interpreter as ELF.

The startup buffer holds 768 bytes including strings and tables. The native limit is 32 argument entries before shebang expansion and eight environment entries. A command can reach the byte limit first. Check the script path and `B:/bin/lua` separately if a script cannot start.

## Source files

[`edos/kernel/exec/elf.c`](../../edos/kernel/exec/elf.c) · [`edos/kernel/exec/image.c`](../../edos/kernel/exec/image.c) · [`ddos/sdk/link.ld`](../../ddos/sdk/link.ld) · [`ddos/sdk/crt.asm`](../../ddos/sdk/crt.asm)

---

[← Privilege domains and trap entry](05-domains.md) · [EDOS chapters](README.md) · [Task memory, heap and mappings →](07-memory.md)
