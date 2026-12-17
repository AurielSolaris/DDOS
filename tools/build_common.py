"""Shared host paths and tool invocation for EDOS and DDOS builds."""

from pathlib import Path
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "build"
BIOS_IMAGE = Path("build/ddos.img")
EFI_DIRECTORY = Path("build/uefi")
EFI_PATH = EFI_DIRECTORY / "EFI/BOOT/BOOTX64.EFI"
SYSTEM_IMAGE = Path("build/system.ext2")

C_FLAGS = (
    "-std=c11", "-Os", "-ffreestanding", "-fno-stack-protector",
    "-fno-unwind-tables", "-fno-asynchronous-unwind-tables",
    "-Wall", "-Wextra", "-Werror",
)
REQUIRED_TOOLS = ("nasm", "clang", "ld.lld", "lld-link", "llvm-objcopy")
I386_FLAGS = ("--target=i386-none-elf", "-m32", "-march=i386", "-fno-pic", *C_FLAGS)

SDK_SOURCES = ("libc.c", "heap.c", "math.c")
SDK_FLAGS = (*I386_FLAGS, "-Iddos/sdk/include", "-Iedos/include",
             "-ffunction-sections", "-fdata-sections")


def run(*command):
    tool = shutil.which(command[0])
    if tool is None:
        raise SystemExit(f"Required tool not found on PATH: {command[0]}")
    subprocess.run((tool, *command[1:]), cwd=ROOT, check=True)
