# 19. Ethernet, ARP and DNS

The launcher attaches a QEMU ISA NE2000 at port `0x300`. Guest and launcher agree on MAC `52:54:00:12:34:56`. The driver uses polled byte transfers. Pages `0x40–0x45` hold outgoing data. The receive ring begins at `0x46` and wraps before `0x80`.

## Trace a lookup

For `PING -c1 google.com` the resolver normalizes ASCII case and checks eight cached entries. A miss starts a DNS query. On first use EDOS initializes the adapter and uses ARP to learn the gateway's Ethernet address. The guest address is `10.0.2.15` and the router is `10.0.2.2`.

The UDP destination is port 53 at `1.1.1.1`. A timeout triggers one attempt at `1.0.0.1`. Reply checks include the server, ports, transaction ID, flags and echoed question. The parser bounds-checks records and takes the first matching address type. A and AAAA records occupy separate cache entries. Lifetime is capped at 300 seconds and includes the shortest answer TTL seen through the matching record.

## Isolate failures

Test the gateway, an external numeric address, then a hostname. The first bypasses public routing and DNS. An ICMP timeout from a public resolver does not establish that its UDP service is unavailable. An AAAA response confirms address resolution even if the host lacks an IPv6 route.

## Source files

[`src/drivers/ne2000.c`](../../src/drivers/ne2000.c) · [`src/include/ne2000.h`](../../src/include/ne2000.h) · [`edos/kernel/io/net.c`](../../edos/kernel/io/net.c) · [`boot.py`](../../boot.py)

---

[← Console, keyboard and mouse](18-console.md) · [EDOS chapters](README.md) · [ICMP and IPv6 neighbor discovery →](20-echo.md)
