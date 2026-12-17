# 8. BusyBox and runit startup

Build a system with the shell and desktop, then ask the launcher to enter the init session.

```sh
python build.py --runit --desktop --htop
python boot.py --runit
```

After the BusyBox prompt opens, try `pwd`, `/bin/busybox ls /bin` and `desktop`. Esc should return to the same session. Use `htop` there to see the tasks in that session.

## What actually starts the shell

Runit runs as PID 1. Stages 1 and 3 are short scripts that exit successfully. Stage 2 exports `PATH=/bin` and `TERM=linux`, changes to `D:/` when possible and starts `/bin/sh -i` with input and output redirected to `/dev/tty`. If the shell exits, the loop sleeps for a second and starts another one.

The image also contains a shell service script, login profile and supervision utilities. Stage 2 currently launches its own interactive shell directly. Editing the separate login service alone will therefore have no effect on that loop. Startup changes must be packaged into a new system image.

## Limits

General service supervision still needs writable service state and additional FIFO and lock support. Full terminal job control and a complete runit shutdown path remain pending. Use the direct DDOS console for its built-in `DOAS` authorization.

## Source files

[`system/etc/runit/1`](../../system/etc/runit/1) · [`system/etc/runit/2`](../../system/etc/runit/2) · [`system/etc/runit/3`](../../system/etc/runit/3) · [`system/etc/service/shell/run`](../../system/etc/service/shell/run) · [`system/etc/profile`](../../system/etc/profile) · [`ddos/ports/runit/build.sh`](../../ddos/ports/runit/build.sh)

---

[← Musl and the port build system](07-ports.md) · [DDOS chapters](README.md) · [Testing the network in layers →](09-network.md)
