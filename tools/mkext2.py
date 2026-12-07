"""Format legacy and sparse multi-group DDOS ext2 data volumes."""

import os
from pathlib import Path
from struct import pack_into
from tempfile import NamedTemporaryFile
from time import time
from uuid import uuid4

BLOCK = 1024
BLOCKS = 4096
INODES = 128
ROOT_BLOCK = 5 + INODES * 128 // BLOCK


def mark(bitmap, start, end):
    for index in range(start, end):
        bitmap[index // 8] |= 1 << (index % 8)


def image(block_count=BLOCKS):
    disk = bytearray(BLOCK * block_count)
    free_blocks = block_count - ROOT_BLOCK - 1
    free_inodes = INODES - 10
    now = int(time())

    superblock = memoryview(disk)[BLOCK:2 * BLOCK]
    pack_into("<13I", superblock, 0,
              INODES, block_count, 0, free_blocks, free_inodes, 1, 0, 0,
              BLOCK * 8, BLOCK * 8, INODES, 0, now)
    pack_into("<6H", superblock, 52, 0, 0xFFFF, 0xEF53, 1, 1, 0)
    pack_into("<7I", superblock, 64, now, 0, 0, 1, 0, 11, 128)
    pack_into("<III", superblock, 92, 0, 2, 0)
    superblock[104:120] = uuid4().bytes
    superblock[120:129] = b"DDOS_DATA"

    pack_into("<IIIHHH", disk, 2 * BLOCK, 3, 4, 5, free_blocks, free_inodes, 1)
    blocks = memoryview(disk)[3 * BLOCK:4 * BLOCK]
    inodes = memoryview(disk)[4 * BLOCK:5 * BLOCK]
    mark(blocks, 0, ROOT_BLOCK)
    mark(blocks, block_count - 1, BLOCK * 8)
    mark(inodes, 0, 10)
    mark(inodes, INODES, BLOCK * 8)

    root = 5 * BLOCK + 128
    pack_into("<HHIIIIIHHI", disk, root, 0o40755, 0, BLOCK, now, now, now, 0, 0, 2, 2)
    pack_into("<I", disk, root + 40, ROOT_BLOCK)
    pack_into("<IHBB1s", disk, ROOT_BLOCK * BLOCK, 2, 12, 1, 2, b".")
    pack_into("<IHBB2s", disk, ROOT_BLOCK * BLOCK + 12, 2, BLOCK - 12, 2, 2, b"..")
    return disk


def create_if_missing(path: Path):
    if path.exists():
        return False
    data = image()
    try:
        with path.open("xb") as output:
            output.write(data)
    except FileExistsError:
        return False
    return True

GIB = 1024 ** 3
MAX_DATA_GIB = 32
GROUP_BLOCKS = BLOCK * 8


def has_backup(group):
    if group <= 1:
        return True
    for base in (3, 5, 7):
        power = group
        while power % base == 0:
            power //= base
        if power == 1:
            return True
    return False


def write_sparse_volume(output, size_gib):
    """Write only ext2 metadata. Inode tables and data start as sparse holes."""
    blocks = size_gib * GIB // BLOCK
    groups = (blocks - 1 + GROUP_BLOCKS - 1) // GROUP_BLOCKS
    descriptor_blocks = (groups * 32 + BLOCK - 1) // BLOCK
    descriptors = bytearray(descriptor_blocks * BLOCK)
    layout = []
    for group in range(groups):
        start = 1 + group * GROUP_BLOCKS
        count = min(GROUP_BLOCKS, blocks - start)
        bitmap = start + (1 + descriptor_blocks if has_backup(group) else 0)
        metadata = bitmap - start + 2 + INODES * 128 // BLOCK
        used_blocks = metadata + (group == 0)
        free_blocks = count - used_blocks
        free_inodes = INODES - (10 if group == 0 else 0)
        pack_into("<IIIHHH", descriptors, group * 32, bitmap, bitmap + 1, bitmap + 2,
                  free_blocks, free_inodes, int(group == 0))
        layout.append((start, count, bitmap, used_blocks, free_blocks, free_inodes))

    # Reuse the legacy superblock fields and root inode/directory templates.
    template = image()
    superblock = template[BLOCK:2 * BLOCK]
    pack_into("<5I", superblock, 0, groups * INODES, blocks, 0,
              sum(group[4] for group in layout), sum(group[5] for group in layout))
    pack_into("<I", superblock, 100, 1)  # sparse_super
    output.truncate(blocks * BLOCK)
    for group, (start, count, bitmap, used_blocks, _, _) in enumerate(layout):
        if has_backup(group):
            pack_into("<H", superblock, 90, group)
            output.seek(start * BLOCK)
            output.write(superblock)
            output.write(descriptors)
        block_bits = bytearray(BLOCK)
        mark(block_bits, 0, used_blocks)
        mark(block_bits, count, GROUP_BLOCKS)
        inode_bits = bytearray(BLOCK)
        if group == 0:
            mark(inode_bits, 0, 10)
        mark(inode_bits, INODES, BLOCK * 8)
        output.seek(bitmap * BLOCK)
        output.write(block_bits)
        output.write(inode_bits)

    root = template[5 * BLOCK + 128:5 * BLOCK + 256]
    root_block = layout[0][0] + layout[0][3] - 1
    pack_into("<I", root, 40, root_block)
    output.seek((layout[0][2] + 2) * BLOCK + 128)
    output.write(root)
    output.seek(root_block * BLOCK)
    output.write(template[ROOT_BLOCK * BLOCK:(ROOT_BLOCK + 1) * BLOCK])


def mark_sparse(output):
    if os.name != "nt":
        return
    from ctypes import WinDLL, WinError, byref, wintypes
    from msvcrt import get_osfhandle

    device_io = WinDLL("kernel32", use_last_error=True).DeviceIoControl
    returned = wintypes.DWORD()
    if not device_io(wintypes.HANDLE(get_osfhandle(output.fileno())), wintypes.DWORD(0x000900C4),
                     None, 0, None, 0, byref(returned), None):  # FSCTL_SET_SPARSE
        raise WinError()


def create_sparse_if_missing(path: Path, size_gib: int):
    if not 1 <= size_gib <= MAX_DATA_GIB:
        raise ValueError(f"data size must be between 1 and {MAX_DATA_GIB} GiB")
    if path.exists():
        return False
    with NamedTemporaryFile(dir=path.parent, prefix=f".{path.name}.", delete=False) as output:
        temporary = Path(output.name)
        try:
            mark_sparse(output)
            write_sparse_volume(output, size_gib)
            output.close()
            try:
                os.link(temporary, path)
            except FileExistsError:
                return False
            return True
        finally:
            output.close()
            temporary.unlink()
