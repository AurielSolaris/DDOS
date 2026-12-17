# 20. ICMP and IPv6 neighbor discovery

Two interfaces coexist. `NtIcmpSendEcho` sends one IPv4 request and waits synchronously. `NtIcmpEcho` accepts a checked `struct edos_echo` and a send or receive operation. [Lua ping](../ddos/12-ping.md) uses the latter so it can schedule requests independently of replies.

## Packet budget

| Family | Header calculation at MTU 1500 | Maximum data |
| --- | --- | --- |
| IPv4 | 1500 − 20 − 8 | 1472 bytes |
| IPv6 | 1500 − 40 − 8 | 1452 bytes |

The request contains a packed peer address, sequence, data size, TTL or hop limit and pattern. The kernel derives an identifier from the task PID. Receive validates checksums and matches the peer and identifier. For recognized ICMP errors it checks the quoted request. A zero poll result means no matching reply was returned in that call.

## IPv6 path

The static guest is `fec0::15`. Neighbor solicitation discovers `fec0::2`. EDOS handles solicitations for its own address and computes ICMPv6 checksums using the pseudo-header. The implementation handles direct ICMPv6 without extension headers or fragmentation.

Try `PING6 -c1 fec0::2` to exercise the adapter. `PING6 -c1 ::1` uses the internal loopback path and cannot validate Ethernet. Timing includes user-space polling. A reported zero milliseconds means the measurement did not cross a timer tick.

## Source files

[`edos/include/edos/net.h`](../../edos/include/edos/net.h) · [`edos/kernel/io/net.c`](../../edos/kernel/io/net.c) · [`edos/kernel/io/checksum.h`](../../edos/kernel/io/checksum.h) · [`ddos/ports/lua/edos_net.c`](../../ddos/ports/lua/edos_net.c)

---

[← Ethernet, ARP and DNS](19-ethernet.md) · [EDOS chapters](README.md) · [TCP streams and the HTTP client →](21-tcp.md)
