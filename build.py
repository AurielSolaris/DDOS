"""Build DDOS for BIOS and x64 UEFI with native LLVM and NASM tools."""

import argparse
from io import BytesIO
from pathlib import Path
import shutil

from tools import build_features, wifi
from tools.build_common import (
    BIOS_IMAGE, BUILD, EFI_PATH, REQUIRED_TOOLS, ROOT, SDK_FLAGS, SDK_SOURCES, SYSTEM_IMAGE, run,
)
from tools.build_edos import build_edos
from tools.disk_image import create_data_if_missing, data_image_format, data_image_path, virtual_size
from tools.host import WINDOWS, arch_linux
from tools.mkext2 import GIB, MAX_DATA_GIB
from tools.system_image import build_system


def build_native_app(source):
    sdk_objects = []
    for file in SDK_SOURCES:
        obj = f"build/user-{Path(file).stem}.o"
        run("clang", *SDK_FLAGS, "-c", f"ddos/sdk/{file}", "-o", obj)
        sdk_objects.append(obj)
    run("nasm", "-f", "elf32", "ddos/sdk/crt.asm", "-o", "build/user-crt.o")
    for name, path in (("process-status", "ddos/sdk/process_status.c"), ("app", source)):
        run("clang", *SDK_FLAGS, "-c", path, "-o", f"build/user-{name}.o")
    run("ld.lld", "-m", "elf_i386", "--gc-sections", "--strip-all", "-T", "ddos/sdk/link.ld",
        "build/user-crt.o", *sdk_objects, "build/user-process-status.o",
        "build/user-app.o", "-o", "build/DDOSAPP.ELF")
    for name in ("doas", "net"):
        run("clang", *SDK_FLAGS, "-c", f"ddos/programs/{name}.c", "-o", f"build/user-{name}.o")
        run("ld.lld", "-m", "elf_i386", "-T", "ddos/sdk/link.ld", "--gc-sections", "--strip-all",
            "build/user-crt.o", *sdk_objects, f"build/user-{name}.o", "-o", f"build/{name}")
    return BUILD / "DDOSAPP.ELF"


def prepare_wallpaper(path):
    if path is None:
        return None
    try:
        from PIL import Image, ImageOps
    except ImportError as error:
        hint = "sudo pacman -S python-pillow" if arch_linux() else "python -m pip install Pillow"
        raise ValueError(f"--wallpaper requires Pillow ({hint})") from error
    with Image.open(path) as image:
        image = ImageOps.exif_transpose(image).convert("RGB")
        image = ImageOps.fit(image, (320, 180), Image.Resampling.LANCZOS)
        encoded = BytesIO()
        image.save(encoded, format="BMP")
        return encoded.getvalue()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    wifi.add_options(parser)
    parser.add_argument("--file", action="append", type=Path, default=[],
                        help="install a file in B:/bin (repeatable)")
    parser.add_argument("--app", type=Path, default=ROOT / "ddos/programs/app.c",
                        help="build a Ring 2 C application in place of the default demo")
    build_features.add_options(parser)
    parser.add_argument("--wallpaper", type=Path,
                        help="import a JPEG, PNG, WebP, or other Pillow-readable desktop image")
    parser.add_argument("--system-image", type=Path, default=ROOT / SYSTEM_IMAGE,
                        help="output path for the ext2 system image")
    parser.add_argument("--data-image", type=Path, help="persistent ext2 data image to create or keep")
    parser.add_argument("--data-gib", type=int, choices=range(1, MAX_DATA_GIB + 1), metavar="GIB",
                        help="size of a new data image in GiB, 1–32 (default: 32)")
    parser.add_argument("--data-format", choices=("qcow2", "raw"),
                        help="disk container format (default: QCOW2, or inferred from --data-image)")
    args = parser.parse_args()
    try:
        if args.wifi is not None:
            wifi_mode = wifi.choose(args.wifi)
        elif args.all:
            wifi_mode = wifi.choose("ask", readonly_on_eof=True)
        else:
            wifi_mode = "off"
    except ValueError as error:
        parser.error(str(error))
    missing = [tool for tool in REQUIRED_TOOLS if not shutil.which(tool)]
    if missing:
        hint = " Install nasm, clang, lld, and llvm with pacman." if arch_linux() else ""
        parser.error(f"Required tools not found on PATH: {', '.join(missing)}.{hint}")
    size_gib = args.data_gib if args.data_gib is not None else MAX_DATA_GIB
    image_format = args.data_format or (data_image_format(args.data_image) if args.data_image else "qcow2")
    data_image = args.data_image or ROOT / data_image_path(size_gib, image_format)
    protected = {ROOT / BIOS_IMAGE, BUILD / "data.ext2", ROOT / EFI_PATH,
                 data_image.resolve()}
    protected.update(path.resolve() for path in BUILD.glob("data-*g.*")
                     if path.suffix in (".ext2", ".qcow2"))
    if args.system_image.resolve() in protected:
        parser.error("--system-image must be separate from the persistent data and boot images")
    if data_image.resolve() in {ROOT / BIOS_IMAGE, ROOT / SYSTEM_IMAGE, ROOT / EFI_PATH}:
        parser.error("--data-image must be separate from the system and boot images")
    if image_format == "qcow2" and (not data_image.exists() or args.data_gib is not None) and not shutil.which("qemu-img"):
        parser.error("qemu-img is required for QCOW2. Install qemu-img or use --data-format raw")
    if args.data_gib is not None and data_image.is_file():
        try:
            actual_size = virtual_size(data_image, image_format)
        except (OSError, ValueError) as error:
            parser.error(f"could not inspect the data image: {error}")
        if actual_size != size_gib * GIB:
            parser.error("the existing data image has a different size. Choose a new --data-image path")
    try:
        wallpaper = prepare_wallpaper(args.wallpaper)
    except (OSError, ValueError) as error:
        parser.error(str(error))
    BUILD.mkdir(exist_ok=True)
    args.system_image.parent.mkdir(parents=True, exist_ok=True)
    try:
        if args.miniskia:
            from tools import build_miniskia
            build_miniskia.build()
        ports = build_features.resolve(args)
        native_app = build_native_app(args.app.resolve())
        build_edos()
        build_system(args.system_image, native_app, args.file, wallpaper=wallpaper,
                     doas=BUILD / "doas", net=BUILD / "net", **ports)
    except PermissionError as error:
        if WINDOWS and getattr(error, "winerror", None) in (5, 32):
            parser.error(f"Windows could not replace {args.system_image}. "
                         "Close the VM using it or pass --system-image with a different path.")
        raise
    except (OSError, ValueError) as error:
        parser.error(str(error))
    try:
        wifi.save_choice(args.system_image, wifi_mode)
    except OSError as error:
        parser.error(f"Could not save Wi-Fi settings ({error})")
    print(f"Built {args.system_image}")
    if wifi_mode != "off":
        label = wifi_mode if wifi_mode in ("current", "readonly") else "saved UUID"
        print(f"Wi-Fi bridge enabled ({label}). Run python boot.py to use it.")
    try:
        data_image.parent.mkdir(parents=True, exist_ok=True)
        if create_data_if_missing(data_image, size_gib, image_format):
            print(f"Created {data_image} ({size_gib} GiB ext2 in {image_format})")
    except (OSError, ValueError) as error:
        parser.error(f"could not create the data image: {error}")


if __name__ == "__main__":
    main()
