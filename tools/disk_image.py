"""Names and host-side operations for persistent DDOS disk images."""

import json
import os
from pathlib import Path
import shutil
import subprocess
from tempfile import TemporaryDirectory

from tools.mkext2 import create_sparse_if_missing


def data_image_path(size_gib, image_format):
    suffix = "qcow2" if image_format == "qcow2" else "ext2"
    return Path("build") / f"data-{size_gib}g.{suffix}"


def data_image_format(path):
    return "qcow2" if path.suffix.lower() == ".qcow2" else "raw"


def qemu_img(*args):
    tool = shutil.which("qemu-img")
    if tool is None:
        raise ValueError("qemu-img is required for QCOW2. Install qemu-img or use --data-format raw")
    result = subprocess.run((tool, *args), capture_output=True, text=True)
    if result.returncode:
        raise ValueError(result.stderr.strip() or "qemu-img failed")
    return result.stdout


def virtual_size(path, image_format):
    if image_format == "raw":
        return path.stat().st_size
    info = json.loads(qemu_img("info", "-U", "-f", "qcow2", "--output=json", path))
    return info["virtual-size"]


def create_data_if_missing(path, size_gib, image_format):
    if image_format == "raw":
        return create_sparse_if_missing(path, size_gib)
    if path.exists():
        return False
    with TemporaryDirectory(prefix=".ddos-disk-", dir=path.parent) as staging:
        raw = Path(staging) / "data.ext2"
        qcow = Path(staging) / "data.qcow2"
        create_sparse_if_missing(raw, size_gib)
        qemu_img("convert", "-f", "raw", "-O", "qcow2", "-o", "cluster_size=4096", raw, qcow)
        try:
            os.link(qcow, path)
        except FileExistsError:
            return False
        return True
