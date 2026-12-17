"""Build the read-only DDOS ext2 system volume from host files."""

from pathlib import Path
from struct import pack_into, unpack_from
from tempfile import NamedTemporaryFile
from time import time

from tools.mkext2 import BLOCK, INODES, ROOT_BLOCK, image, mark


SYSTEM_BLOCKS = BLOCK * 8
RUNIT_PROGRAMS = ("runit", "runit-init", "runsvdir", "runsv", "sv")
DESKTOP_PROGRAMS = ("nano-X", "nanowm", "taskbar", "calculator", "settings", "task_mgr",
                    "file_manager", "notepad", "snake", "calendar", "clock", "desktop")


class SystemImage:
    def __init__(self):
        self.disk = image(SYSTEM_BLOCKS)
        self.disk[BLOCK + 120:BLOCK + 136] = b"DDOS_SYSTEM".ljust(16, b"\0")
        self.next_inode = 11
        self.next_block = ROOT_BLOCK + 1
        self.directories = 1
        self.time = int(time())

    def block(self, data):
        if self.next_block >= SYSTEM_BLOCKS or len(data) > BLOCK:
            raise ValueError("system.ext2 is full")
        number = self.next_block
        self.next_block += 1
        offset = number * BLOCK
        self.disk[offset:offset + len(data)] = data
        return number

    def pointers(self, values):
        table = bytearray(BLOCK)
        pack_into(f"<{len(values)}I", table, 0, *values)
        return self.block(table)

    def content(self, data):
        blocks = [self.block(data[i:i + BLOCK]) for i in range(0, len(data), BLOCK)]
        direct = blocks[:12] + [0] * (12 - min(12, len(blocks)))
        fanout = BLOCK // 4
        single = self.pointers(blocks[12:12 + fanout]) if len(blocks) > 12 else 0
        tail = blocks[12 + fanout:]
        double = 0
        if tail:
            double = self.pointers([
                self.pointers(tail[i:i + fanout]) for i in range(0, len(tail), fanout)
            ])
        return direct + [single, double, 0]

    def reserve_inode(self):
        if self.next_inode > INODES:
            raise ValueError("system.ext2 has no free inodes")
        number = self.next_inode
        self.next_inode += 1
        return number

    def inode(self, number, mode, size, links, blocks, pointers):
        offset = 5 * BLOCK + (number - 1) * 128
        pack_into("<HHIIIIIHHI", self.disk, offset, mode, 0, size,
                  self.time, self.time, self.time, 0, 0, links, blocks * 2)
        pack_into("<15I", self.disk, offset + 40, *pointers)

    def file(self, data, permissions=0o755):
        number = self.reserve_inode()
        start = self.next_block
        pointers = self.content(data)
        self.inode(number, 0o100000 | permissions, len(data), 1, self.next_block - start, pointers)
        return number

    def directory(self, number, parent, entries):
        items = [(".", number, 2), ("..", parent, 2), *entries]
        data = bytearray(BLOCK)
        offset = 0
        for index, (name, inode, kind) in enumerate(items):
            name = name.encode("ascii")
            minimum = (8 + len(name) + 3) & ~3
            size = BLOCK - offset if index == len(items) - 1 else minimum
            if size < minimum or offset + size > BLOCK:
                raise ValueError("system.ext2 directory is full")
            pack_into("<IHBB", data, offset, inode, size, len(name), kind)
            data[offset + 8:offset + 8 + len(name)] = name
            offset += size
        if number == 2:
            block = ROOT_BLOCK
            self.disk[block * BLOCK:(block + 1) * BLOCK] = data
        else:
            block = self.block(data)
            self.directories += 1
        self.inode(number, 0o40755, BLOCK, 2 + sum(kind == 2 for _, _, kind in entries),
                   1, [block] + [0] * 14)

    def finish(self):
        blocks = memoryview(self.disk)[3 * BLOCK:4 * BLOCK]
        inodes = memoryview(self.disk)[4 * BLOCK:5 * BLOCK]
        mark(blocks, ROOT_BLOCK, self.next_block - 1)
        mark(inodes, 10, self.next_inode - 1)
        free_blocks = SYSTEM_BLOCKS - self.next_block
        free_inodes = INODES - self.next_inode + 1
        pack_into("<II", self.disk, BLOCK + 12, free_blocks, free_inodes)
        pack_into("<HHH", self.disk, 2 * BLOCK + 12, free_blocks, free_inodes,
                  self.directories)
        return self.disk


def static_i386(path):
    data = path.read_bytes()
    if len(data) < 52 or data[:7] != b"\x7fELF\x01\x01\x01":
        raise ValueError(f"{path} must be a little-endian i386 ELF32 executable")
    kind, machine = unpack_from("<HH", data, 16)
    offset = unpack_from("<I", data, 28)[0]
    width, count = unpack_from("<HH", data, 42)
    if (kind, machine, width) != (2, 3, 32) or not count or offset + count * width > len(data):
        raise ValueError(f"{path} needs a valid static i386 ELF executable header")
    segments = [unpack_from("<I", data, offset + i * width)[0] for i in range(count)]
    if 1 not in segments or 2 in segments or 3 in segments:
        raise ValueError(f"{path} must be statically linked")
    return data


def install_directory(fs, number, parent, source):
    entries = []
    for path in sorted(source.iterdir()):
        if path.is_dir():
            child = fs.reserve_inode()
            install_directory(fs, child, number, path)
            entries.append((path.name, child, 2))
        else:
            mode = 0o755 if path.parent.name in ("runit", "shell") else 0o644
            entries.append((path.name, fs.file(path.read_bytes(), mode), 1))
    fs.directory(number, parent, entries)


def has_lua_network(data):
    return all(symbol in data for symbol in (b"edos.net\0", b"IcmpSendEcho\0", b"DnsQueryA\0", b"IcmpReceive\0"))


def build_system(output, app, files, busybox=None, runit=None, microwindows=None, wallpaper=None, *, cfdisk=None, auto_part=None, lua=None, luac=None, doas=None, dosvm=None, htop=None, net=None):
    fs = SystemImage()
    binary, configs, temporary, fonts = (fs.reserve_inode() for _ in range(4))
    programs = {"ddosapp": app.read_bytes()}
    if net:
        programs["wifi"] = programs["ping"] = programs["http"] = static_i386(net)
    if busybox:
        data = static_i386(busybox)
        programs.update(busybox=data, sh=data)
    for name, path in (("cfdisk", cfdisk), ("auto-part", auto_part), ("lua", lua), ("luac", luac), ("doas", doas), ("dosvm", dosvm), ("htop", htop)):
        if path:
            programs[name] = static_i386(path)
    if net and lua and has_lua_network(programs["lua"]):
        script = Path(__file__).resolve().parents[1] / "ddos/programs/ping.lua"
        programs["ping"] = programs["ping6"] = script.read_bytes()
    for source, names in ((runit, RUNIT_PROGRAMS), (microwindows, DESKTOP_PROGRAMS)):
        if source:
            for name in names:
                path = source / name
                if name not in DESKTOP_PROGRAMS[1:] or path.is_file():
                    programs[name] = static_i386(path)
    for path in files:
        name = path.name
        if not name.isascii() or len(name) > 80 or name in programs or name in (".", ".."):
            raise ValueError(f"invalid or duplicate system filename {name}")
        programs[name] = path.read_bytes()
    fs.directory(binary, 2, [(name, fs.file(data), 1) for name, data in programs.items()])
    system = Path(__file__).resolve().parents[1] / "system"
    install_directory(fs, configs, 2, system / "etc")
    install_directory(fs, fonts, 2, system / "fonts")
    fs.directory(temporary, 2, [])
    root = [("bin", binary, 2), ("etc", configs, 2), ("tmp", temporary, 2),
            ("fonts", fonts, 2)]
    if wallpaper is not None:
        root.append(("wallpaper.bmp", fs.file(wallpaper, 0o644), 1))
    fs.directory(2, 2, root)
    result = fs.finish()
    with NamedTemporaryFile(dir=output.parent, prefix="system-", delete=False) as temporary:
        path = Path(temporary.name)
        try:
            temporary.write(result)
            temporary.close()
            path.replace(output)
        finally:
            temporary.close()
            path.unlink(missing_ok=True)