# SPDX-License-Identifier: Apache-2.0
"""Exercise MiniSkia feature isolation and incremental archive updates."""

import argparse
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile
import unittest
from unittest.mock import patch

from tools import build_features, build_miniskia as ms


class MiniSkiaTests(unittest.TestCase):
    def test_archive_is_opt_in_and_never_packaged(self):
        parser = argparse.ArgumentParser()
        build_features.add_options(parser)
        self.assertFalse(parser.parse_args([]).miniskia)
        with tempfile.TemporaryDirectory() as temp, patch.object(build_features, "BUILD", Path(temp)):
            args = parser.parse_args(["--miniskia"])
            self.assertTrue(args.miniskia)
            self.assertEqual(build_features.resolve(args), {})

    @unittest.skipUnless(shutil.which("clang") and shutil.which("llvm-ar") and
                         shutil.which("llvm-nm") and shutil.which("ld.lld"), "requires LLVM")
    def test_core_is_self_contained(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            with patch.multiple(ms, BUILD=root, WORK=root / "work"):
                archive = ms.build()
                # Resolve references between archive members before checking
                # that no symbol needs another library or rendering engine.
                combined = root / "combined.o"
                subprocess.run(["ld.lld", "-m", "elf_i386", "-r", "--whole-archive",
                                archive, "-o", combined], check=True)
                undefined = subprocess.check_output(
                    ["llvm-nm", "--undefined-only", "--just-symbol-name", combined], text=True)
                self.assertFalse([line for line in undefined.splitlines()
                                  if line and not line.endswith(":")], undefined)
                for dep in (root / "work/i386").rglob("*.d"):
                    paths = dep.read_text().replace("\\\n", " ").split(":", 1)[1]
                    for name in shlex.split(paths):
                        path = (ms.ROOT / name).resolve()
                        if path.is_relative_to(ms.ROOT):
                            self.assertTrue(path.is_relative_to(ms.SOURCE), path)

    @unittest.skipUnless(shutil.which("clang") and shutil.which("llvm-ar"), "requires LLVM")
    def test_independent_archives(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            with patch.multiple(ms, BUILD=root, WORK=root / "work"):
                narrow = ms.build()
                saved = narrow.read_bytes()
                timestamp = narrow.stat().st_mtime_ns
                wide = ms.build("x86_64")
                self.assertNotEqual(narrow, wide)
                self.assertEqual(narrow.read_bytes(), saved)
                self.assertEqual(narrow.stat().st_mtime_ns, timestamp)
                for archive, elf_class, machine in ((narrow, 1, 3), (wide, 2, 62)):
                    members = subprocess.check_output(["llvm-ar", "t", archive], text=True).splitlines()
                    self.assertCountEqual(members, [p.with_suffix(".o").name for p in ms.sources()])
                    for name in members:
                        obj = subprocess.check_output(["llvm-ar", "p", archive, name])
                        self.assertEqual(obj[:5], b"\x7fELF" + bytes([elf_class]))
                        self.assertEqual(int.from_bytes(obj[18:20], "little"), machine)
                with patch.object(ms, "run", side_effect=AssertionError("cross-target rebuild")):
                    ms.build("x86_64")
                    ms.build()

    @unittest.skipUnless(shutil.which("clang") and shutil.which("llvm-ar"), "requires LLVM")
    def test_incremental(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            source = root / "source tree"
            shutil.copytree(ms.SOURCE, source)
            with patch.multiple(ms, SOURCE=source, BUILD=root, WORK=root / "work"):
                archive = ms.build()
                bundle = (root / "libminiskia.LICENSE.txt").read_bytes()
                for name in ("LICENSE", "NOTICE", "LICENSES/Skia.txt"):
                    self.assertIn((source / name).read_bytes(), bundle)
                self.assertIn(b"Apache License", bundle)
                self.assertNotIn(b"MIT License", bundle)
                obj = root / "work/i386/core/surface.o"
                os.utime(obj, (1, 1))
                ms.build()
                self.assertGreater(obj.stat().st_mtime, 1)
                with patch.object(ms, "run", side_effect=AssertionError("unexpected rebuild")):
                    ms.build()
                extra = source / "core/extra.c"
                extra.write_text("int extra(void) { return 1; }\n")
                ms.build()
                self.assertIn(b"extra.o", subprocess.check_output(["llvm-ar", "t", archive]))
                extra.unlink()
                ms.build()
                self.assertNotIn(b"extra.o", subprocess.check_output(["llvm-ar", "t", archive]))
