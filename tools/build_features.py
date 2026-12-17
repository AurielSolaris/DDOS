"""Resolve DDOS port selections and build missing outputs in dependency order."""

import subprocess
from pathlib import Path

from tools.build_common import BUILD, ROOT, run
from tools.system_image import DESKTOP_PROGRAMS, RUNIT_PROGRAMS, has_lua_network

# Each output maps to the script that produces it. Some scripts produce two.
PORTS = {
    "busybox": "busybox", "runit": "runit", "microwindows": "microwindows",
    "cfdisk": "cfdisk", "auto-part": "cfdisk", "lua": "lua", "luac": "lua",
    "dosvm": "dosvm", "htop": "htop",
}
DIRECTORIES = {"runit": RUNIT_PROGRAMS, "microwindows": DESKTOP_PROGRAMS}
REFERENCES = {"busybox": ("busybox",), "runit": ("runit",), "htop": ("htop",),
              "microwindows": ("microwindows", "freetype")}


def add_options(parser):
    parser.add_argument("--all", action="store_true", help="include every port and configure Wi-Fi")
    parser.add_argument("--desktop", action="store_true", help="include NanoWM and desktop apps")
    parser.add_argument("--miniskia", action="store_true", help="also build the MiniSkia static archive")
    for name in PORTS:
        kind = "DIR" if name in DIRECTORIES else "FILE"
        parser.add_argument(f"--{name}", nargs="?", const=True, type=Path, metavar=kind,
                            help=f"include {name}, building missing binaries or using a supplied {kind}")


def complete(name, path):
    if name in DIRECTORIES:
        return all((path / program).is_file() for program in DIRECTORIES[name])
    return path.is_file()


def build_missing(scripts):
    if not scripts:
        return
    lib = BUILD / "musl-sysroot/usr/lib"
    needs_musl = not ((lib / "libc.a").is_file() and any((lib / "gcc").rglob("libgcc.a")))
    refs = {ref for script in scripts for ref in REFERENCES.get(script, ())}
    if needs_musl:
        refs.add("musl")
    try:
        if any(not (ROOT / ".ref" / ref / ".git").exists() for ref in refs):
            run("sh", "tools/setup-references.sh")
        if needs_musl:
            run("sh", "tools/build-musl.sh")
        for script in scripts:
            print(f"Building {script}", flush=True)
            run("sh", f"tools/build-{script}.sh")
    except subprocess.CalledProcessError as error:
        raise ValueError(f"{error.cmd[-1]} failed with exit code {error.returncode}") from error


def resolve(args):
    choices = {name: getattr(args, name.replace("-", "_")) for name in PORTS}
    selected = {name for name, value in choices.items() if value is not None}
    if args.desktop:
        selected.add("microwindows")
    if args.all:
        selected.update(PORTS)
    if choices["lua"] is True:
        selected.add("luac")
    if choices["cfdisk"] is True:
        selected.add("auto-part")
    if "runit" in selected:
        selected.add("busybox")
    # Preserve automatic discovery on ordinary builds and path-only invocations.
    discover = not args.all and not any(value is True for value in choices.values())
    paths = {}
    scripts = {}
    for name, script in PORTS.items():
        value = choices[name]
        path = value if isinstance(value, Path) else BUILD / name
        if name in selected:
            stale_lua = (name == "lua" and not isinstance(value, Path) and path.is_file()
                         and not has_lua_network(path.read_bytes()))
            if stale_lua or not complete(name, path):
                if isinstance(value, Path):
                    raise ValueError(f"--{name} has missing binaries at {path}")
                scripts[script] = None
        elif not discover or not complete(name, path):
            continue
        paths[name] = path

    build_missing(scripts)
    for name, path in paths.items():
        if not complete(name, path):
            raise ValueError(f"Missing --{name} output after build at {path}")
    return {name.replace("-", "_"): path for name, path in paths.items()}
