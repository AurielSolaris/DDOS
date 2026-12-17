# 21. TCP streams and the HTTP client

The initial TCP implementation supports one active outgoing IPv4 connection. Socket creation allocates a task handle and a shared `VFS_TCP` file. The active owner is the file object, so duplicate handles share the connection.

## Trace a request

1. `WSAConnect` selects a local port, starts the handshake and waits for a matching acknowledgment.
2. `WSASend` accepts at most 536 bytes per call. It advances the sequence number and waits for acknowledgment. A peer may send response bytes in that same segment.
3. `WSARecv` first consumes buffered bytes. The receive buffer holds 1,460 bytes. A FIN advances the acknowledgment and allows the application to drain data before EOF.
4. The last file reference calls `NetClose`. Closing one duplicate alone cannot release the stream.

The compact native API accepts host-order integers. The i386 adapter reads the address structure and converts network-order fields. Both paths reach the same connection state.

## Reproduce locally

```sh
python tools/tests/network.py
```

The test serves a 3,600-byte body over host loopback and checks the complete guest output. Receiving the status line alone would miss a truncated response. The current implementation lacks retransmission, nonblocking readiness and TLS. A synchronous timeout can delay the whole session. See [the HTTP client guide](../ddos/13-http.md) for the wire request.

## Source files

[`edos/kernel/io/net.c`](../../edos/kernel/io/net.c) · [`edos/kernel/io/files.c`](../../edos/kernel/io/files.c) · [`edos/abi/native/dispatch.c`](../../edos/abi/native/dispatch.c) · [`ddos/sdk/include/winsock.h`](../../ddos/sdk/include/winsock.h)

---

[← ICMP and IPv6 neighbor discovery](20-echo.md) · [EDOS chapters](README.md) · [Framebuffer mapping and presentation →](22-graphics.md)
