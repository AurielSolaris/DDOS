# 9. Testing the network in layers

Start a Lua-enabled build with the ordinary QEMU user network. The host can use wired Ethernet or Wi-Fi. The optional profile bridge controls host Wi-Fi operations separately.

```text
PING -c1 10.0.2.2
PING6 -c1 fec0::2
PING -c1 1.1.1.1
PING -c1 google.com
HTTP example.com
```

## Read the results

| Observation | What has been established |
| --- | --- |
| `localhost` replies | Internal guest echo processing works. |
| `10.0.2.2` replies | The adapter, ARP and local IPv4 gateway work. |
| `fec0::2` replies | ICMPv6 works on the QEMU link. |
| A hostname prints an address but loses probes | Resolution succeeded. Investigate the route and echo policy. |
| HTTP returns a redirect | A TCP exchange succeeded. The client prints the redirect. |

The resolver asks Cloudflare over UDP. It can resolve an IPv6 address using an IPv4 DNS transport. A working AAAA lookup therefore does not establish an external IPv6 route. Internet echo can also be filtered independently of HTTP.

For a test without external services run `python tools/tests/network.py` on the host. It checks a body larger than one TCP receive buffer. See [network implementation](../edos/19-ethernet.md) for addresses, discovery and cache behavior.

## Source files

[`boot.py`](../../boot.py) · [`src/drivers/ne2000.c`](../../src/drivers/ne2000.c) · [`edos/kernel/io/net.c`](../../edos/kernel/io/net.c) · [`tools/tests/network.py`](../../tools/tests/network.py)

---

[← BusyBox and runit startup](08-runit.md) · [DDOS chapters](README.md) · [Host Wi-Fi integration →](10-wifi.md)
