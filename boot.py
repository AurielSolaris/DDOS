"""Find QEMU and boot DDOS."""

import argparse
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

from tools import wifi
from tools.build_common import BIOS_IMAGE, EFI_DIRECTORY, EFI_PATH, ROOT, SYSTEM_IMAGE
from tools.disk_image import data_image_format, data_image_path
from tools.host import LINUX, WINDOWS, arch_linux
from tools.mkext2 import MAX_DATA_GIB

DATA = data_image_path(MAX_DATA_GIB, "qcow2")
DEFAULT_RAM_MIB, MAX_RAM_MIB = 4096, 8192
EMULATORS = ("qemu-system-i386", "qemu-system-x86_64")


def find_qemu(uefi=False):
    names = EMULATORS[1:] if uefi else EMULATORS
    for name in names:
        if executable := shutil.which(name):
            return Path(executable).resolve()

    if WINDOWS:
        for variable in ("ProgramFiles", "ProgramW6432", "ProgramFiles(x86)"):
            directory = os.environ.get(variable)
            if not directory:
                continue
            for name in names:
                executable = Path(directory) / "qemu" / f"{name}.exe"
                if executable.is_file():
                    return executable

    return None


def find_firmware(qemu):
    shared_dirs = (qemu.parent / "share", qemu.parent.parent / "share")
    bundled = tuple((directory / "edk2-x86_64-code.fd", directory / "edk2-i386-vars.fd")
                    for directory in shared_dirs)
    linux_firmware = (
        (Path("/usr/share/edk2/x64/OVMF_CODE.4m.fd"), Path("/usr/share/edk2/x64/OVMF_VARS.4m.fd")),
        (Path("/usr/share/OVMF/x64/OVMF_CODE.4m.fd"), Path("/usr/share/OVMF/x64/OVMF_VARS.4m.fd")),
        (Path("/usr/share/edk2/x64/OVMF_CODE.fd"), Path("/usr/share/edk2/x64/OVMF_VARS.fd")),
        (Path("/usr/share/OVMF/OVMF_CODE_4M.fd"), Path("/usr/share/OVMF/OVMF_VARS_4M.fd")),
        (Path("/usr/share/OVMF/OVMF_CODE.fd"), Path("/usr/share/OVMF/OVMF_VARS.fd")),
    )
    for code, variables in (*linux_firmware, *bundled) if LINUX else bundled:
        if code.is_file() and variables.is_file():
            return code, variables
    hint = "Install edk2-ovmf." if arch_linux() else "Install QEMU’s EDK II or OVMF firmware."
    raise SystemExit(f"x64 UEFI firmware was not found. {hint}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--uefi", action="store_true", help="boot with x64 UEFI and GOP")
    startup_options = parser.add_mutually_exclusive_group()
    startup_options.add_argument("--runit", action="store_true", help="boot UEFI with runit as PID 1")
    startup_options.add_argument("--calculator", action="store_true", help="boot UEFI and open the calculator")
    wifi.add_options(parser)
    parser.add_argument("--debug-log", type=Path, help="write guest debug console output to a file")
    parser.add_argument("--system-image", type=Path, default=SYSTEM_IMAGE, help="ext2 system image to boot")
    parser.add_argument("--usb-image", type=Path, help="attach a raw image as a USB 2.0 storage device")
    storage = parser.add_mutually_exclusive_group()
    storage.add_argument("--data-image", type=Path, help="persistent ext2 data image to attach")
    storage.add_argument("--data-gib", type=int, choices=range(1, MAX_DATA_GIB + 1), metavar="GIB",
                         help="attach a numbered data image (default: 32 GiB)")
    parser.add_argument("--data-format", choices=("qcow2", "raw"), help="override the disk container format")
    memory = parser.add_mutually_exclusive_group()
    memory.add_argument("--ram-mib", type=int, help="fixed guest RAM in MiB (64–8192, default: 4096)")
    memory.add_argument("--ram-gib", type=int, choices=(4, 8), help="fixed guest RAM preset in GiB")
    parser.add_argument("--vram-mib", type=int, choices=(16, 32, 64, 128, 256, 512),
                        default=512, help="Standard VGA memory in MiB (default: 512)")
    args = parser.parse_args()
    try:
        wifi_mode = (wifi.choose(args.wifi) if args.wifi is not None
                     else wifi.saved_choice(ROOT / args.system_image))
    except (OSError, ValueError) as error:
        parser.error(str(error))
    if wifi_mode != "off" and (not LINUX or not shutil.which("nmcli")):
        parser.error("Wi-Fi integration requires a Linux host with NetworkManager and nmcli")
    ram_mib = args.ram_gib * 1024 if args.ram_gib is not None else args.ram_mib
    if ram_mib is None:
        ram_mib = DEFAULT_RAM_MIB
    if not 64 <= ram_mib <= MAX_RAM_MIB:
        parser.error(f"--ram-mib must be between 64 and {MAX_RAM_MIB}")
    machine = ("-m", str(ram_mib), "-vga", "none",
               "-netdev", "user,id=lan", "-device", "ne2k_isa,netdev=lan,mac=52:54:00:12:34:56",
               "-device", f"VGA,vgamem_mb={args.vram_mib}")
    startup_app = "runit" if args.runit else "calculator" if args.calculator else None
    args.uefi |= startup_app is not None
    startup = ("-fw_cfg", f"name=opt/ddos/{startup_app},string=1") if startup_app else ()
    debug = ()
    if args.debug_log:
        debug = ("-debugcon", f"file:{args.debug_log.resolve().as_posix()}")

    if not (ROOT / (EFI_PATH if args.uefi else BIOS_IMAGE)).is_file():
        raise SystemExit("DDOS image is missing. Run python build.py first.")
    qemu = find_qemu(args.uefi)
    if qemu is None:
        hint = "Install qemu-system-x86." if arch_linux() else "Install QEMU and add it to PATH."
        raise SystemExit(f"QEMU was not found. {hint}")

    data_disk = ()
    data_path = args.data_image or DATA
    if args.data_image is None and (args.data_gib is not None or args.data_format):
        data_path = data_image_path(args.data_gib or MAX_DATA_GIB, args.data_format or "qcow2")
    image_format = args.data_format or data_image_format(data_path)
    data_image = ROOT / data_path
    if data_image.is_file():
        option = data_image.as_posix().replace(",", ",,")
        data_disk = ("-drive", f"file={option},format={image_format},if=ide,index=1")
    else:
        parser.error(f"data image was not found: {data_image}. Run python build.py or pass --data-image")
    usb = ()
    if args.usb_image:
        image = args.usb_image.resolve()
        if not image.is_file():
            parser.error(f"USB disk image was not found: {image}")
        option = image.as_posix().replace(",", ",,")
        usb = ("-device", "usb-ehci,id=ddos_usb", "-drive",
               f"file={option},format=raw,if=none,id=ddos_usb_disk",
               "-device", "usb-storage,bus=ddos_usb.0,drive=ddos_usb_disk")
    try:
        with tempfile.TemporaryDirectory(prefix="ddos-qemu-") as scratch:
            scratch = Path(scratch)
            system_image = ROOT / args.system_image
            if system_image.is_file():
                # Keep QEMU from locking the rebuildable system image on Windows.
                system_copy = scratch / "system.ext2"
                shutil.copyfile(system_image, system_copy)
                system_option = system_copy.as_posix().replace(",", ",,")
                data_disk += ("-drive", f"file={system_option},format=raw,if=ide,index=2")
            elif startup_app or args.system_image != SYSTEM_IMAGE:
                raise SystemExit(f"DDOS system image was not found: {system_image}")
            if args.uefi:
                code, variables = find_firmware(qemu)
                code_path = code.as_posix().replace(",", ",,")
                vars_path = Path(shutil.copyfile(variables, scratch / "vars.fd"))
                esp = scratch / "esp"
                shutil.copytree(ROOT / EFI_DIRECTORY, esp)
                vars_option = vars_path.as_posix().replace(",", ",,")
                esp_option = esp.as_posix().replace(",", ",,")
                command = (
                    qemu, *machine,
                    "-drive", f"if=pflash,unit=0,format=raw,readonly=on,file={code_path}",
                    "-drive", f"if=pflash,unit=1,format=raw,file={vars_option}",
                    "-drive", f"file=fat:rw:{esp_option},format=raw,if=ide,index=0", *data_disk, *startup, *debug,
                )
            else:
                boot_image = scratch / "ddos.img"
                shutil.copyfile(ROOT / BIOS_IMAGE, boot_image)
                boot_option = boot_image.as_posix().replace(",", ",,")
                command = (qemu, *machine, "-drive", f"file={boot_option},format=raw,if=floppy",
                           "-boot", "a", *data_disk, *debug)
            if wifi_mode != "off":
                profile = None if wifi_mode == "readonly" else wifi_mode
                try:
                    return wifi.run_with_wifi((*command, *usb), ROOT, profile)
                except (ValueError, subprocess.SubprocessError) as error:
                    parser.error(f"Wi-Fi integration failed ({error})")
            return subprocess.run((*command, *usb), cwd=ROOT).returncode
    except OSError as error:
        raise SystemExit(f"Could not launch QEMU: {error}") from error


if __name__ == "__main__":
    raise SystemExit(main())
