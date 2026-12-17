# 11. Lua and bytecode

Use `python build.py --lua` to include the static Lua 5.5.1 interpreter and luac. At the DDOS prompt try `LUA -e "print(6 * 7)"`. The expected result is 42. `LUA` alone starts the interactive prompt. Ctrl-D at an empty prompt exits.

## A complete script

Save this as `echo.lua` on the host.

```lua
local net = require("edos.net")
local gateway = 0x0a000202
local ms, err = net.IcmpSendEcho(gateway)
assert(ms, "gateway echo failed, error " .. tostring(err))
print(("Local gateway replied in %d ms"):format(ms))
```

Package it with `python build.py --lua --file echo.lua`, then boot. On a writable data image run

```text
LUA B:/bin/echo.lua
LUAC -o D:/echo.luac B:/bin/echo.lua
LUA D:/echo.luac
```

Both runs should report a nonnegative time. Lua treats zero as true. A local reply within one clock tick is valid.

## How modules load

The port preloads `edos.net` at interpreter startup. File-based modules search the current directory and versioned paths under `B:/lib/lua`. Native shared-library loading is unavailable. Compile bytecode with the guest's matching compiler. A host compiler can differ in bytecode version, integer size or machine representation.

For the larger workload see [the regression chapter](24-testing.md).

## Source files

[`ddos/ports/lua/build.sh`](../../ddos/ports/lua/build.sh) · [`ddos/ports/lua/lua-ddos.patch`](../../ddos/ports/lua/lua-ddos.patch) · [`ddos/ports/lua/edos_net.c`](../../ddos/ports/lua/edos_net.c) · [`tools/tests/stress.lua`](../../tools/tests/stress.lua)

---

[← Host Wi-Fi integration](10-wifi.md) · [DDOS chapters](README.md) · [Lua ping and ping6 →](12-ping.md)
