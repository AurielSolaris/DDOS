"""Compare every documented service and compatibility mapping against the code."""

from collections import Counter
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[2]
document = (ROOT / "docs/edos/11-services.md").read_text()
linux = (ROOT / "edos/abi/linux_i386/syscalls.c").read_text()
native = (ROOT / "edos/abi/native/services.c").read_text()
dispatch = (ROOT / "edos/abi/native/dispatch.c").read_text()
headers = "\n".join(path.read_text() for path in (ROOT / "edos/include/edos").glob("*.h"))


def check(label, expected, actual):
    missing = Counter(expected) - Counter(actual)
    extra = Counter(actual) - Counter(expected)
    if missing or extra:
        raise SystemExit(f"{label} missing {list(missing)}, extra or duplicate {list(extra)}")
    print(f"{label} covers {len(actual)} calls")


ids = re.findall(r"(Nt\w+) = (0x[0-9a-f]+)", headers)
names = dict(ids)
check("Unique IDs", set(names.values()), [number for _, number in ids])
cases = re.findall(r"case (Nt\w+):", native + dispatch)
cases.extend(re.findall(r"service != (NtExit\w+)", dispatch))
check("EDOS dispatch", list(names), cases)
table = re.findall(r"\[(\d+)\] = (Nt\w+), /\* (\w+) \*/", linux)
rows = re.findall(r"^\| (\d+) \| `(\w+)` \| `\w+` \| `(Nt\w+)` \| (0x\w+) \|", document, re.M)
check("i386", [(n, source, target, names[target]) for n, target, source in table], rows)
compat = re.findall(r"^\| \d \| (0x\w+) \| (\w+) \| (Nt\w+) \|", document, re.M)
aliases = re.findall(r"((?:DDOS|EDOS)_\w+) = (Nt\w+)", headers)
check("Aliases", [(names[name], alias, name) for alias, name in aliases], compat)
check("Map", list(names), [row[2] for row in rows + compat])
