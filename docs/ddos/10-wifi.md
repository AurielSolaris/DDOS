# 10. Host Wi-Fi integration

On a Linux host with NetworkManager and `nmcli`, begin with read-only access.

```sh
python build.py --all --wifi readonly
python boot.py
```

In DDOS use `WIFI STATUS` and `WIFI LIST`. The first reports radio and device state. The second lists visible networks. This uses a COM2 bridge to the host. The guest Ethernet adapter continues to carry IP traffic.

## Choose permission deliberately

| Host option | Effect |
| --- | --- |
| `--wifi` | Prompt for a selection |
| `--wifi current` | Resolve the active host Wi-Fi UUID at boot |
| `--wifi UUID` | Select the specified saved profile |
| `--wifi readonly` | Permit status and listing only |
| `--no-wifi` | Omit the bridge |

A build choice is stored on the host under `build/` and checked against the image path and content. A boot option overrides it for one launch. A plain rebuild clears that image's selection.

With an authorized profile, **any guest program can request activation of that host connection**. `WIFI CONNECT` submits the request asynchronously. Check status afterward. The bridge limits connection requests to one per 30 seconds and accepts no guest-supplied passwords or command lines.

If several profiles are active, use `nmcli -f NAME,UUID,TYPE connection show` and select the Wi-Fi UUID explicitly. An unavailable bridge does not prevent ordinary QEMU networking.

## Source files

[`tools/wifi.py`](../../tools/wifi.py) · [`src/drivers/wlan.c`](../../src/drivers/wlan.c) · [`ddos/programs/net.c`](../../ddos/programs/net.c) · [`tools/tests/test_wifi.py`](../../tools/tests/test_wifi.py)

---

[← Testing the network in layers](09-network.md) · [DDOS chapters](README.md) · [Lua and bytecode →](11-lua.md)
