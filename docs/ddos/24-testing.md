# 24. Host and guest regression tests

Run host checks from the repository root. The Lua harness supplies simulated replies and timeouts, so failures here can be reproduced without a guest.

```sh
python -m unittest tools.tests.test_docs tools.tests.test_build_features tools.tests.test_wifi
python -m unittest tools.tests.test_sdk_libc tools.tests.test_miniskia
python tools/build_miniskia.py --test
python tools/tests/syscall_map.py
lua tools/tests/ping.lua
```

## MiniSkia in EDOS

The host test command above also links two freestanding ELF32 programs.
The following commands install both under short names on a test image.

```sh
cp build/miniskia/i386/smoke.elf build/msbase
cp build/miniskia/i386/raster_smoke.elf build/mscheck
python build.py --file build/msbase --file build/mscheck --system-image build/ms-test.ext2
python boot.py --system-image build/ms-test.ext2
```

At the DDOS prompt, run each command separately.

```text
RUN /bin/msbase
RUN /bin/mscheck
```

Expect `Native exit 0` twice. The compact test wraps a small caller buffer,
clears it and checks premultiplication. The normal executable tests native
math and 64 allocate, draw, verify and free cycles using 128 × 64 tiles.
A return of 1 indicates math failure in the normal program, 2 indicates
allocation failure, 3 indicates a raster mismatch, 4 indicates a path
failure and 5 indicates a paint or image failure. Use
`python tools/build_miniskia.py --arch all --test` to check both ELF
targets. Only the i386 programs run inside EDOS. The [path checks](../../ddos/graphics/miniskia/tests/path.c) include
a separate host winding oracle. The guest fills a transformed curve through
a second path and checks the resulting pixels. Neither program opens
a display. See the [pixel fixtures](../../ddos/graphics/miniskia/tests/raster.c)
and [memory contract](../../ddos/graphics/miniskia/API.md).

## Exercise the guest

```sh
python build.py --all --no-wifi --file tools/tests/stress.lua --system-image build/test.ext2
python tools/tests/network.py --system-image build/test.ext2 --lua-stress
```

This uses a BIOS snapshot with the default `build/data-32g.qcow2` and a temporary HTTP server. The harness types commands through the monitor and reads the debug console. It checks local gateway replies, option handling, cancellation, HTTP transfer and guest Lua compilation and execution. Public probes require the optional `--live` flag.

If the first prompt never appears, verify boot media and the data image. If ping works but bytecode compilation fails, check for `luac` and `stress.lua` on the selected B: volume. The custom system image keeps the ordinary B: volume separate. The build still updates shared boot artifacts and feature settings. Rebuild your preferred configuration afterward.

## Source files

[`tools/tests/test_docs.py`](../../tools/tests/test_docs.py) · [`tools/tests/network.py`](../../tools/tests/network.py) · [`tools/tests/stress.lua`](../../tools/tests/stress.lua) · [`tools/tests/ping.lua`](../../tools/tests/ping.lua) · [`tools/tests/syscall_map.py`](../../tools/tests/syscall_map.py)

---

[← Wallpaper and glass panels](23-wallpaper.md) · [DDOS chapters](README.md) · [Ship and verify a new program →](25-packaging.md)
