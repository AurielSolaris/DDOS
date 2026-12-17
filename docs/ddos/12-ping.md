# 12. Lua ping and ping6

With the bundled interpreter, `PING` and `PING6` execute the same Lua script. The invoked name sets the default address family. Without a compatible Lua module the native `PING HOST` fallback sends one IPv4 echo.

```text
PING -c 3 -i 0.5 -s 32 -p a5 10.0.2.2
PING6 -c1 fec0::2
PING -4nq -c3 -I eth0 google.com
PING -v -W 2 -w 5 -c 3 huggingface.co
```

The first command requests 32 payload bytes. Expect **40 bytes** in each echo line because the ICMP header contributes eight bytes. The TTL shown belongs to the reply. `-t` controls the outgoing request.

## Timing and completion

Without a count or deadline the script runs until Ctrl-C or Esc. `-i` sets a send interval. `-A` can bring the next probe forward after a reply. Both respect a 200 ms minimum. `-W` sets the final wait when no reply has arrived. `-w` bounds the entire echo phase after resolution.

A late response can arrive after a later sequence. The script retains 1,024 sequence slots. Duplicate replies contribute to timing but cannot improve the delivery count. No replies means failure. With a deadline and a requested count, a partial result also returns failure.

See the [complete option table](../../README.md#lua-ping-and-ping6) for payload limits and supported sources. Run `lua tools/tests/ping.lua` on the host to reproduce late, duplicate and missing replies deterministically.

## Source files

[`ddos/programs/ping.lua`](../../ddos/programs/ping.lua) · [`ddos/ports/lua/edos_net.c`](../../ddos/ports/lua/edos_net.c) · [`tools/tests/ping.lua`](../../tools/tests/ping.lua) · [`edos/include/edos/net.h`](../../edos/include/edos/net.h)

---

[← Lua and bytecode](11-lua.md) · [DDOS chapters](README.md) · [HTTP and the Winsock-style SDK →](13-http.md)
