"""Boot a snapshot of the default BIOS build and exercise DDOS networking."""

import argparse
import http.server
import subprocess
import tempfile
import threading
import time
from functools import partial
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def smoke(directory, port, body, args):
    log = directory / "debug.log"
    command = [
        "qemu-system-i386", "-m", "512", "-snapshot", "-boot", "a",
        "-drive", "file=build/ddos.img,format=raw,if=floppy",
        "-drive", "file=build/data-32g.qcow2,format=qcow2,if=ide,index=1",
        "-drive", f"file={args.system_image.as_posix().replace(',', ',,')},format=raw,if=ide,index=2",
        "-netdev", "user,id=lan", "-device", "ne2k_isa,netdev=lan,mac=52:54:00:12:34:56",
        "-display", "none", "-debugcon", f"file:{log}", "-monitor", "stdio",
    ]
    with subprocess.Popen(command, cwd=ROOT, stdin=subprocess.PIPE, stdout=subprocess.DEVNULL) as vm:
        try:
            def wait_for(marker, start=0, timeout=10):
                end = time.monotonic() + timeout
                while time.monotonic() < end and vm.poll() is None:
                    if log.exists() and marker in log.read_bytes()[start:]:
                        return
                    time.sleep(0.05)
                raise RuntimeError(log.read_text() if log.exists() else "QEMU failed to boot")

            def key(name):
                vm.stdin.write(f"sendkey {name} 15\n".encode())
                vm.stdin.flush()
                time.sleep(0.05)

            def send(line):
                keys = {"/": "slash", "-": "minus", " ": "spc", ".": "dot",
                        ":": "shift-semicolon", "\n": "ret"}
                for ch in line + "\n":
                    key(keys.get(ch, "shift-" + ch.lower() if ch.isupper() else ch))

            def run(line, expected, status=0):
                start = log.stat().st_size
                send(line)
                wait_for(f"Native exit {status}".encode(), start)
                wait_for(expected, start)
                return log.read_bytes()[start:]

            wait_for(b"D:/>")
            lua_ping = b"#!/bin/lua\nlocal net" in args.system_image.read_bytes()
            ping = "ping -c1 " if lua_ping else "ping "
            reply = b"bytes from " if lua_ping else b"Reply from "
            run(ping + "10.0.2.2", reply + b"10.0.2.2")
            if lua_ping:
                run("ping -4nv -c 3 -s 15 -p ab -t 43 -i 0.2 -I eth0 10.0.2.2",
                    b"3 packets transmitted, 3 packets received, 0% packet loss")
                run("ping6 -c1 -W2 fec0::2", b"bytes from fec0::2")
                run("ping -6 -c1 ::1", b"bytes from ::1")
                quiet = run("ping -qA -c3 -I lo localhost", b"3 packets received")
                if b"bytes from " in quiet:
                    raise RuntimeError("quiet mode printed a reply")
                run("ping -c4 -w0.3 localhost", b"1 packets transmitted", status=1)
                run("ping -s1473 localhost", b"1472", status=1)
                start = log.stat().st_size
                send("ping 10.0.2.2")
                wait_for(b"seq=0", start)
                key("ctrl-c")
                wait_for(b"ping statistics", start)
                wait_for(b"Native exit 0", start)
            send(f"http 10.0.2.2:{port}")
            wait_for(b"HTTP/1.0 200 OK")
            wait_for(body + b"Native exit 0")
            if args.lua_stress:
                start = log.stat().st_size
                send("luac -o d:/test.luac b:/bin/stress.lua")
                wait_for(b"Native exit 0", start)
                start = log.stat().st_size
                send("lua d:/test.luac")
                wait_for(b"LUA STRESS PASS", start, 90)
                wait_for(b"Native exit 0", start)
                print(log.read_bytes()[start:].decode())
            if args.live:
                for host in ("google.com", "duckduckgo.com", "bing.com", "huggingface.co"):
                    result = run(ping + host, reply)
                    print(host, result.split(reply)[1].splitlines()[0].decode())
        finally:
            vm.terminate()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--live", action="store_true", help="also ping search engines and Hugging Face")
    parser.add_argument("--system-image", type=Path, default=ROOT / "build/system.ext2")
    parser.add_argument("--lua-stress", action="store_true", help="compile and run B:/bin/stress.lua")
    args = parser.parse_args()
    args.system_image = args.system_image.resolve()
    with tempfile.TemporaryDirectory() as temp:
        directory = Path(temp)
        body = b"hello guest " * 300
        (directory / "index.html").write_bytes(body)
        handler = partial(http.server.SimpleHTTPRequestHandler, directory=temp)
        with http.server.HTTPServer(("127.0.0.1", 0), handler) as server:
            threading.Thread(target=server.serve_forever, daemon=True).start()
            try:
                smoke(directory, server.server_port, body, args)
            finally:
                server.shutdown()
