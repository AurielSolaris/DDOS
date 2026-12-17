"""Optional Linux NetworkManager bridge for the DDOS COM2 guest device."""

import hashlib
import os
import socket
import subprocess
import threading
import time
from uuid import UUID

from tools.build_common import BUILD


def add_options(parser):
    options = parser.add_mutually_exclusive_group()
    options.add_argument("--wifi", nargs="?", const="ask", metavar="current|UUID|readonly",
                         help="choose a Wi-Fi profile interactively or specify current, a UUID or readonly")
    options.add_argument("--wifi-profile", dest="wifi", metavar="UUID",
                         help="allow activation of a saved host Wi-Fi profile")
    options.add_argument("--no-wifi", dest="wifi", action="store_const", const="off",
                         help="disable the host Wi-Fi bridge")


def choose(mode, *, readonly_on_eof=False):
    if mode == "ask":
        print("Wi-Fi profile for DDOS (wifi connect can change the host connection)")
        print("  1. Use the system's connected Wi-Fi at boot")
        print("  2. Enter a saved Wi-Fi profile UUID")
        print("  3. Read-only status and network list")
        try:
            answer = input("Choose [1/2/3] or paste a UUID: ").strip()
            if answer == "2":
                mode = input("Wi-Fi profile UUID: ").strip()
            else:
                mode = {"1": "current", "3": "readonly"}.get(answer, answer)
        except EOFError:
            if readonly_on_eof:
                print("No input available. Using read-only Wi-Fi.")
                return "readonly"
            raise ValueError("Specify --wifi current, --wifi UUID or --wifi readonly") from None
    if mode in ("current", "readonly", "off"):
        return mode
    try:
        return str(UUID(mode))
    except ValueError:
        raise ValueError("Expected current, readonly or a saved Wi-Fi profile UUID") from None


def settings_path(image):
    # Only use local build settings, never a file supplied alongside an imported image.
    key = hashlib.sha256(os.fsencode(image.resolve())).hexdigest()
    return BUILD / f"wifi-{key}.conf"


def image_digest(image):
    digest = hashlib.sha256()
    with image.open("rb") as source:
        for chunk in iter(lambda: source.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def save_choice(image, mode):
    path = settings_path(image)
    if mode == "off":
        path.unlink(missing_ok=True)
        return
    path.write_text(f"{image_digest(image)}\n{mode}\n", encoding="ascii")


def saved_choice(image):
    path = settings_path(image)
    if not image.is_file() or not path.is_file():
        return "off"
    lines = path.read_text(encoding="ascii").splitlines()
    if len(lines) != 2 or lines[0] != image_digest(image):
        return "off"
    return choose(lines[1])


def current_profile():
    connections = nmcli("-t", "-f", "TYPE,UUID", "connection", "show", "--active")
    profiles = set()
    for line in connections.splitlines():
        kind, _, profile = line.partition(":")
        if kind in ("wifi", "802-11-wireless"):
            profiles.add(str(UUID(profile)))
    if not profiles:
        raise ValueError("No active Wi-Fi connection. Use --wifi UUID or --wifi readonly")
    if len(profiles) > 1:
        raise ValueError("Multiple active Wi-Fi connections. Select one with --wifi UUID")
    return profiles.pop()


def nmcli(*args):
    result = subprocess.run(
        ["nmcli", "--colors", "no", *args], env={**os.environ, "LC_ALL": "C"},
        stdin=subprocess.DEVNULL, capture_output=True, timeout=3, check=True,
    )
    return result.stdout.decode("utf-8", "replace").strip()


def check_profile(profile):
    uuid = str(UUID(profile))
    kind = nmcli("-g", "connection.type", "connection", "show", "uuid", uuid)
    if kind not in ("wifi", "802-11-wireless"):
        raise ValueError("The allowed profile must be a saved Wi-Fi connection")
    return uuid


def request(operation, profile):
    if operation == b"S":
        radio = nmcli("radio", "wifi")
        devices = nmcli("-t", "-f", "TYPE,DEVICE,STATE,CONNECTION", "device", "status")
        wifi = [row for row in devices.splitlines() if row.startswith("wifi:")]
        return f"Host Wi-Fi {radio}\n" + ("\n".join(wifi) or "No Wi-Fi adapter")
    if operation == b"L":
        return nmcli("-f", "IN-USE,SSID,SIGNAL,SECURITY", "device", "wifi", "list",
                     "--rescan", "auto") or "No networks found"
    if operation == b"C":
        if not profile:
            raise ValueError("Connect requires --wifi-profile UUID on the host")
        nmcli("--wait", "0", "connection", "up", "uuid", profile)
        return "Connection requested. Check wifi status."
    raise ValueError("Unknown Wi-Fi command")


def serve(channel, profile):
    # The guest supplies only one operation byte. No guest strings reach nmcli.
    last_connect = -30
    with channel:
        try:
            while operation := channel.recv(1):
                try:
                    if operation == b"C" and profile:
                        now = time.monotonic()
                        if now - last_connect < 30:
                            raise ValueError("Wait 30 seconds between connection requests")
                        last_connect = now
                    message = request(operation, profile)
                    status = b"+"
                except ValueError as error:
                    status, message = b"-", str(error)
                except (OSError, subprocess.SubprocessError):
                    status, message = b"-", "Host NetworkManager request failed"
                clean = "".join(c if c == "\n" or " " <= c <= "~" else "?" for c in message)
                channel.sendall(status + clean[:2046].encode("ascii") + b"\n\0")
        except OSError:
            return


def run_with_wifi(command, cwd, profile=None):
    if profile == "current":
        profile = current_profile()
    if profile:
        profile = check_profile(profile)
    host, guest = socket.socketpair()
    with host, guest:
        fd = guest.fileno()
        options = ("-chardev", f"socket,id=wlan,fd={fd}",
                   "-device", "isa-serial,index=1,chardev=wlan")
        with subprocess.Popen((*command, *options), cwd=cwd, pass_fds=(fd,)) as vm:
            guest.close()
            threading.Thread(target=serve, args=(host, profile), daemon=True).start()
            return vm.wait()
