# 4. The DDOS command shell

At a `D:/>` prompt, use a new directory name for this exercise. On a fresh writable data disk try

```text
mkdir D:/guide
cd D:/guide
write first.txt one line of text
type first.txt
ren first.txt second.txt
dir
cd ..
```

The listing should contain `second.txt`. Commands are matched without regard to ASCII case. Native ext2 filenames are case-sensitive. `WRITE` takes a space-free path followed by the rest of the text. Use Notepad for multiline editing.

## Pick the right launcher

| Command | Resolution |
| --- | --- |
| `RUN` | The SDK program at `/bin/ddosapp` |
| `RUN /bin/other` | A packaged native executable or script |
| `LUA D:/guide/test.lua` | Interpreter with the script path as an argument |
| `DOS HELLO.COM` | DOS VM and the guest COM loader |
| `NANOWM` | Direct desktop startup |

The shell is linked into EDOS. It tracks a directory and printable path per drive. Enter `B:` to switch volumes and `D:` to return. Native argument parsing accepts quoted groups, a 255-character input line and up to 31 arguments following the executable. The initial task stack imposes a separate byte limit.

The BusyBox prompt after `RUNIT` has its own parser and commands. Use lowercase executable paths there. See [the init chapter](08-runit.md).

## Source files

[`src/kernel/shell.c`](../../src/kernel/shell.c) · [`src/kernel/console.c`](../../src/kernel/console.c) · [`src/fs/vfs.c`](../../src/fs/vfs.c)

---

[← Packaging the system and data images](03-images.md) · [DDOS chapters](README.md) · [Persistent disks and USB →](05-storage.md)
