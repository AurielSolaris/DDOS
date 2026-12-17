# SPDX-License-Identifier: Apache-2.0
"""Build the scalar MiniSkia archive for EDOS or run native host checks."""

import argparse
from pathlib import Path
import shlex
import subprocess

if __package__:
    from .build_common import BUILD, I386_FLAGS, ROOT, SDK_FLAGS, SDK_SOURCES, run
else:
    from build_common import BUILD, I386_FLAGS, ROOT, SDK_FLAGS, SDK_SOURCES, run

SOURCE = ROOT / "ddos/graphics/miniskia"
WORK = BUILD / "miniskia"
HOST = ("-std=c11", "-fno-vectorize", "-fno-slp-vectorize", "-Wall", "-Wextra", "-Werror")
SANITIZE = ("-fsanitize=address,undefined", "-fno-sanitize-recover=all", "-fno-omit-frame-pointer")


def update(output, command, inputs, depfile=None, temporary=None):
    """Record only successful commands. Rebuild if any input disappeared."""
    stamp = output.with_name(output.name + ".cmd")
    signature = shlex.join(map(str, command))
    if output.exists() and stamp.exists() and stamp.read_text() == signature:
        if depfile is None or depfile.exists():
            if depfile:
                deps = depfile.read_text().replace("\\\n", " ").split(":", 1)[1]
                inputs = [ROOT / name for name in shlex.split(deps)]
            if all(p.exists() and p.stat().st_mtime_ns <= output.stat().st_mtime_ns for p in inputs):
                return
    output.parent.mkdir(parents=True, exist_ok=True)
    stamp.unlink(missing_ok=True)
    print(signature, flush=True)
    try:
        if temporary:
            temporary.unlink(missing_ok=True)
        run(*command)
        if temporary:
            temporary.replace(output)
    except subprocess.CalledProcessError as error:
        raise ValueError(f"Command failed ({error.returncode}) {signature}") from error
    stamp.write_text(signature)


def compile_c(source, folder, flags, base=None):
    obj = folder / source.relative_to(base or SOURCE).with_suffix(".o")
    depfile = obj.with_suffix(".d")
    update(obj, ("clang", *flags, "-I", SOURCE / "include", "-MD", "-MT", "obj",
                 "-MF", depfile, "-c", source, "-o", obj), [source], depfile)
    return obj


def sources():
    return sorted((SOURCE / "core").rglob("*.c"))


def build():
    folder = WORK / "i386"
    objects = [compile_c(src, folder, I386_FLAGS) for src in sources()]
    archive = BUILD / "libminiskia.a"
    # A fresh archive prevents deleted source files from leaving stale members.
    temp = folder / "libminiskia.a"
    update(archive, ("llvm-ar", "rcs", temp, *objects), objects, temporary=temp)
    notices = BUILD / "libminiskia.LICENSE.txt"
    text = b"\n".join((SOURCE / name).read_bytes()
                      for name in ("NOTICE", "LICENSE", "LICENSES/Skia.txt"))
    if not notices.exists() or notices.read_bytes() != text:
        notices.write_bytes(text)
    return archive


def host(name, flags):
    folder = WORK / name
    objects = [compile_c(src, folder, flags) for src in [*sources(), SOURCE / "tests" / f"{name}.c"]]
    exe = folder / f"{name}.exe"
    update(exe, ("clang", *flags, *objects, "-o", exe), objects)
    run(str(exe))


def smoke(archive):
    folder = WORK / "i386"
    crt = folder / "crt.o"
    sdk = ROOT / "ddos/sdk"
    update(crt, ("nasm", "-f", "elf32", sdk / "crt.asm", "-o", crt), [sdk / "crt.asm"])
    obj = compile_c(SOURCE / "tests/smoke.c", folder, I386_FLAGS)
    exe = folder / "smoke.elf"
    script = sdk / "link.ld"
    update(exe, ("ld.lld", "-m", "elf_i386", "-T", script, crt, obj, archive, "-o", exe),
           [script, crt, obj, archive])
    # Rasterization exceeds the compact SDK code page. Exercise a normal
    # static i386 image, retaining the compact surface-only check above.
    sdk_objects = [compile_c(sdk / name, folder / "sdk", SDK_FLAGS, sdk) for name in SDK_SOURCES]
    raster_obj = compile_c(SOURCE / "tests/raster_smoke.c", folder, SDK_FLAGS)
    raster_exe = folder / "raster_smoke.elf"
    update(raster_exe, ("ld.lld", "-m", "elf_i386", "-static", "-e", "_start",
                        crt, raster_obj, *sdk_objects, "--whole-archive", archive, "-o", raster_exe),
           [crt, raster_obj, *sdk_objects, archive])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--scalar", action="store_true", help="select portable C (currently the only backend)")
    parser.add_argument("--test", action="store_true", help="run host tests and link the SDK smoke ELF")
    parser.add_argument("--no-sanitize", action="store_true", help="omit host sanitizers if unavailable")
    parser.add_argument("--bench", action="store_true", help="time host scalar operations")
    args = parser.parse_args()
    try:
        archive = build()
        if args.test:
            for suite in ("foundation", "raster"):
                host(suite, (*HOST, "-O1", "-g", *(() if args.no_sanitize else SANITIZE)))
            smoke(archive)
        if args.bench:
            host("benchmark", (*HOST, "-O2"))
    except (ValueError, OSError, subprocess.CalledProcessError) as error:
        parser.error(str(error))


if __name__ == "__main__":
    main()
