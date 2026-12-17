# 1. What runs in EDOS

EDOS is the 32-bit protected-mode kernel. DDOS supplies the programs, configuration and images you run on it. The source boundary crosses directories. Start with the object lists in `tools/build_edos.py` to find what actually links into the kernel.

## Follow a command

From the repository root, build the smallest example that also includes Lua.

```sh
python build.py --lua --no-wifi
python boot.py
```

At the DDOS prompt enter `PING -c1 10.0.2.2`. The path through the system is unusually useful for learning the kernel.

1. `kernel_main` in `src/kernel/shell.c` mounts volumes. The linked shell recognizes `PING` and builds arguments for `B:/bin/ping`.
2. `native_session` creates task zero. The image loader finds a shebang and opens the static Lua executable.
3. Lua calls the EDOS network binding. An `INT 80h` reaches the native gateway, which checks the service number. The echo handler validates the request and uses the NE2000.
4. Lua prints statistics. The scheduler reports the initial task's exit and returns to the shell.

## Locate a change

| Change | Start here |
| --- | --- |
| Packet length validation | [Echo processing](20-echo.md) |
| What `-c` means | [DDOS ping](../ddos/12-ping.md) |
| How the script becomes executable | [Image loading](06-images.md) |
| Which binaries ship | [DDOS packaging](../ddos/03-images.md) |

A program can fail before sending anything. Verify that `DIR B:/bin` shows both `ping` and `lua` before investigating Ethernet.

## Source files

[`tools/build_edos.py`](../../tools/build_edos.py) · [`src/kernel/shell.c`](../../src/kernel/shell.c) · [`edos/kernel/task/session.c`](../../edos/kernel/task/session.c) · [`edos/abi/native/services.c`](../../edos/abi/native/services.c)

---

[EDOS chapters](README.md) · [Building and linking the kernel →](02-kernel-build.md)
