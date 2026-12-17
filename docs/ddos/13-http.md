# 13. HTTP and the Winsock-style SDK

Serve a directory containing a small test file named `hello.txt`. Run this host command from that directory in a separate terminal.

```sh
python -m http.server 8000 --bind 127.0.0.1
```

With the standard QEMU network, try `HTTP http://10.0.2.2:8000/hello.txt` from DDOS. Expect a status line, response headers, a blank line and the file content. Stop the host server after testing. Serve only files intended for the guest.

## Trace the client

The client separates host, optional port and path. A dotted IPv4 literal skips DNS. A name requires `DnsQueryA`. `WSASocketA` allocates a handle and `WSAConnect` opens the TCP stream. The request includes a Host header and asks the server to close the connection.

A successful send can accept only part of the request. The program advances by the count returned and loops. Receiving similarly continues until EOF. It uses a shared static buffer so a 2 KiB request does not consume half the compact program's stack.

## Interpret errors

A 404 means an HTTP server answered. Check the path relative to the host server's working directory. A redirect to HTTPS also confirms a response. DDOS currently prints it without following it. There is no TLS negotiation or chunk decoding. See [TCP internals](../edos/21-tcp.md) for connection and timeout limits.

## Source files

[`ddos/programs/net.c`](../../ddos/programs/net.c) · [`ddos/sdk/include/winsock.h`](../../ddos/sdk/include/winsock.h) · [`edos/kernel/io/net.c`](../../edos/kernel/io/net.c)

---

[← Lua ping and ping6](12-ping.md) · [DDOS chapters](README.md) · [DOS binaries and DOSVM →](14-dos.md)
