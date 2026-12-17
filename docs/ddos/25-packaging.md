# 25. Ship and verify a new program

Save the [C example](06-sdk.md) as `hello.c`, the [Lua example](11-lua.md) as `echo.lua` and the [COM example](14-dos.md) as `hello.asm`. From their directory at the repository root, run

```sh
nasm -f bin hello.asm -o HELLO.COM
python build.py --all --no-wifi --app hello.c --file HELLO.COM --file echo.lua --system-image build/lab.ext2
python boot.py --system-image build/lab.ext2
```

At the DDOS prompt, try each route independently.

| Input | Expected output | Dependency |
| --- | --- | --- |
| `RUN` | Hello from DDOS | Native executable selected by `--app` |
| `DOS HELLO.COM` | Hello from DOS | DOS emulator and packaged COM bytes |
| `LUA B:/bin/echo.lua` | Local gateway replied in a measured number of milliseconds | Lua, network bindings and QEMU networking |

Each successful program returns status zero. The Lua example uses a numeric address and needs no public DNS.

## Promote a program into the distribution

`--file` installs a basename into `B:/bin`. Avoid duplicate names. For an integrated feature follow an existing port through option parsing, dependency selection and the program table in `build_system`. Add a shell shortcut only if the program needs one. Test both the minimal feature selection and `--all`, then document the guest invocation and expected result.

## Source files

[`build.py`](../../build.py) · [`tools/build_features.py`](../../tools/build_features.py) · [`tools/system_image.py`](../../tools/system_image.py) · [`src/kernel/shell.c`](../../src/kernel/shell.c)

---

[← Host and guest regression tests](24-testing.md) · [DDOS chapters](README.md)
