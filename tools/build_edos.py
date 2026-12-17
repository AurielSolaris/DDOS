"""Build the EDOS kernel and x86 firmware artifacts."""

import struct

from tools.build_common import BIOS_IMAGE, BUILD, C_FLAGS, EFI_PATH, I386_FLAGS, ROOT, run


KERNEL_FLAGS = (*I386_FLAGS, "-Isrc/include", "-Iedos/include", "-Iedos")


def make_boot_image(boot, kernel):
    size, _, reserved, copies, _, total, media, fat_size = (
        struct.unpack_from("<HBHBHHBH", boot, 11)
    )
    if len(boot) != size or len(kernel) > (reserved - 1) * size:
        raise ValueError("kernel does not fit in the boot loader's reserved sectors")
    image = bytearray(total * size)
    image[:size] = boot
    image[size:size + len(kernel)] = kernel
    for copy in range(copies):
        offset = (reserved + copy * fat_size) * size
        image[offset:offset + 3] = bytes((media, 0xFF, 0xFF))
    return image


# The kernel currently links the DDOS bootstrap shell as well.
KERNEL_COMPONENTS = {
    "power": "src/arch/x86/power.c",
    "ehci": "src/drivers/ehci.c",
    "usb-storage": "src/drivers/usb-storage.c",
    "block": "src/drivers/block.c",
    "ata": "src/drivers/ata.c",
    "ext2-read": "src/fs/ext2/read.c",
    "ext2-write": "src/fs/ext2/write.c",
    "fat12": "src/fs/fat12.c",
    "vfs": "src/fs/vfs.c",
    "console": "src/kernel/console.c",
    "domains": "src/arch/x86/domains.c",
    "dos": "src/kernel/dos.c",
    "dos-files": "src/kernel/dos_files.c",
    "native-elf": "edos/kernel/exec/elf.c",
    "native-clock": "src/arch/x86/native_clock.c",
    "shell": "src/kernel/shell.c",
}


NATIVE_COMPONENTS = {
    "wlan": "src/drivers/wlan.c",
    "ne2000": "src/drivers/ne2000.c",
    "net": "edos/kernel/io/net.c",
    "user_memory": "edos/kernel/mm/user_memory.c",
    "image": "edos/kernel/exec/image.c",
    "process": "edos/kernel/task/process.c",
    "signals": "edos/kernel/task/signals.c",
    "scheduler": "edos/kernel/task/scheduler.c",
    "session": "edos/kernel/task/session.c",
    "files": "edos/kernel/io/files.c",
    "local": "edos/kernel/io/local.c",
    "devices": "edos/kernel/io/devices.c",
    "deadline": "edos/kernel/task/deadline.c",
    "desktop": "edos/kernel/startup/desktop.c",
    "doas": "edos/kernel/security/doas.c",
    "dos-services": "edos/abi/dos/services.c",
    "dispatch": "edos/abi/native/dispatch.c",
    "native": "edos/abi/native/services.c",
    "linux_i386": "edos/abi/linux_i386/syscalls.c",
}


# Preserve the existing low-memory layout while tagging extended code and data.
EXTENDED_COMPONENTS = {
    "ext2-read": (".text", ".rodata.cst16"),
    "ext2-write": (".text", ".rodata.str1.1"),
    "ehci": (".text",),
    "usb-storage": (".text", ".rodata"),
    "native-clock": (".text", ".rodata"),
}


def build_kernel_components():
    objects = ["build/protected.o"]
    run("nasm", "-f", "elf32", "src/arch/x86/protected.asm", "-o", objects[0])
    domain_entry = "build/domain-entry.o"
    run("nasm", "-f", "elf32", "src/arch/x86/domain_entry.asm", "-o", domain_entry)
    objects.append(domain_entry)
    for name, source in (KERNEL_COMPONENTS | NATIVE_COMPONENTS).items():
        target = f"build/{name}.o"
        run("clang", *KERNEL_FLAGS, "-Oz", "-c", source, "-o", target)
        if name in NATIVE_COMPONENTS:
            run("llvm-objcopy", "--prefix-alloc-sections=.edos.extended.runtime", target)
        elif sections := EXTENDED_COMPONENTS.get(name):
            rename = [f"--rename-section={section}=.edos.extended.{name}{section}"
                      for section in sections]
            run("llvm-objcopy", *rename, target)
        objects.append(target)
    return objects


def build_uefi(objects):
    esp = ROOT / EFI_PATH.parent
    esp.mkdir(parents=True, exist_ok=True)
    run("nasm", "-f", "elf32", "src/boot/uefi/entry.asm", "-o", "build/uefi-entry.o")
    run("clang", *KERNEL_FLAGS, "-Isrc/drivers/video", "-c", "src/boot/uefi/platform.c", "-o", "build/uefi-platform.o")
    run("clang", *KERNEL_FLAGS, "-Oz", "-c", "src/drivers/ps2.c", "-o", "build/ps2.o")
    run("ld.lld", "-m", "elf_i386", "-T", "src/arch/x86/kernel.ld", "build/uefi-entry.o", "build/ps2.o",
        "build/uefi-platform.o", *objects,
        "-o", "build/uefi-kernel.elf", "-Map=build/uefi-kernel.map")
    run("llvm-objcopy", "-O", "binary", "build/uefi-kernel.elf", "build/uefi-kernel.bin")
    run("nasm", "-f", "win64", "src/boot/uefi/payload.asm", "-o", "build/uefi-payload.obj")
    run("clang", "--target=x86_64-pc-windows-msvc", "-mno-red-zone", *C_FLAGS,
        "-Isrc/include", "-c", "src/boot/uefi/loader.c", "-o", "build/uefi-loader.obj")
    run("lld-link", "/machine:x64", "/subsystem:efi_application", "/entry:efi_main",
        "/nodefaultlib", "/out:build/uefi/EFI/BOOT/BOOTX64.EFI",
        "build/uefi-loader.obj", "build/uefi-payload.obj")


def build_edos():
    """Build the kernel and firmware artifacts consumed by the DDOS image build."""
    BUILD.mkdir(exist_ok=True)
    run("nasm", "-f", "bin", "src/boot/bios/sector.asm", "-o", "build/boot.bin")
    run("nasm", "-f", "elf32", "src/boot/bios/platform.asm", "-o", "build/platform.o")
    objects = build_kernel_components()
    run("ld.lld", "-m", "elf_i386", "-T", "src/arch/x86/kernel.ld",
        "build/platform.o", *objects, "-o", "build/kernel.elf", "-Map=build/kernel.map")
    run("llvm-objcopy", "-O", "binary", "build/kernel.elf", "build/kernel.bin")
    image = make_boot_image((BUILD / "boot.bin").read_bytes(),
                            (BUILD / "kernel.bin").read_bytes())
    (ROOT / BIOS_IMAGE).write_bytes(image)
    build_uefi(objects)
    print(f"Built {BIOS_IMAGE} and {EFI_PATH}")


if __name__ == "__main__":
    build_edos()
