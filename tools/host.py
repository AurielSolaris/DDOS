"""Host platform information for the DDOS build and QEMU launcher."""

import platform
import sys

WINDOWS = sys.platform == "win32"
LINUX = sys.platform.startswith("linux")


def arch_linux():
    if not LINUX:
        return False
    try:
        release = platform.freedesktop_os_release()
    except OSError:
        return False
    return release.get("ID") == "arch" or "arch" in release.get("ID_LIKE", "").split()
