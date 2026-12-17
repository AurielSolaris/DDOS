"""Exercise the native SDK with a bounded mock of EDOS page services."""

import ctypes as c
import math
from pathlib import Path
import random
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest

from tools.build_common import ROOT


@unittest.skipUnless(shutil.which("clang") and sys.platform.startswith("linux"),
                     "Linux host shared object checks require clang")
class SdkTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        lib = Path(tmp.name) / "sdk.so"
        subprocess.run(["clang", "-shared", "-nostdlib", "-Wl,-Bsymbolic,-z,defs", "-fPIC",
                        "-std=c11", "-ffreestanding", "-fno-stack-protector", "-O2", "-Iddos/sdk/include", "-Iedos/include",
                        "ddos/sdk/libc.c", "ddos/sdk/heap.c", "ddos/sdk/math.c",
                        "tools/tests/sdk_pages.c", "-o", lib], cwd=ROOT, check=True)
        cls.sdk = c.CDLL(str(lib))
        ptr, size = c.c_void_p, c.c_size_t
        for name, result, args in [
            ("malloc", ptr, [size]), ("calloc", ptr, [size, size]), ("free", None, [ptr]),
            ("realloc", ptr, [ptr, size]), ("reallocarray", ptr, [ptr, size, size]),
            ("memmove", ptr, [ptr, ptr, size]), ("memcmp", c.c_int, [ptr, ptr, size]),
        ]:
            f = getattr(cls.sdk, name)
            f.restype, f.argtypes = result, args
        for name in ("fabsf", "floorf", "ceilf", "sqrtf", "sinf", "cosf"):
            f = getattr(cls.sdk, name)
            f.restype, f.argtypes = c.c_float, [c.c_float]

    def test_heap(self):
        lib = self.sdk
        huge = c.c_size_t(-1).value
        self.assertFalse(lib.malloc(huge))
        self.assertFalse(lib.calloc(huge, 2))
        lib.free(None)
        blocks = [lib.calloc(4, 8) for _ in range(40)]
        self.assertEqual(lib.page_count(), 1)
        for i, p in enumerate(blocks):
            self.assertTrue(p and p % 16 == 0)
            self.assertEqual(c.string_at(p, 32), bytes(32))
            c.memset(p, i, 32)
        for p in blocks[::2]:
            lib.free(p)
        p = blocks[1]
        self.assertFalse(lib.reallocarray(p, huge, 4))
        self.assertFalse(lib.realloc(p, 65536))
        self.assertEqual(c.string_at(p, 32), bytes([1])*32)
        p = lib.realloc(p, 5000)
        self.assertTrue(p)
        self.assertEqual(c.string_at(p, 32), bytes([1])*32)
        self.assertEqual(lib.page_count(), 3)
        lib.free(p)
        for i in range(3, 40, 2):
            self.assertEqual(c.string_at(blocks[i], 32), bytes([i])*32)
            lib.free(blocks[i])
        self.assertEqual(lib.page_count(), 0)
        p = lib.realloc(None, 12)
        self.assertTrue(p)
        self.assertFalse(lib.realloc(p, 0))
        self.assertEqual(lib.page_count(), 0)

    def test_heap_fragmentation(self):
        rng = random.Random(42)
        lib = self.sdk
        live = {}
        for _ in range(1500):
            index = rng.randrange(32)
            old, data = live.get(index, (None, b""))
            if old:
                self.assertEqual(c.string_at(old, len(data)), data)
            n = rng.choice([0, 1, 63, 127, 256, 4096, 8192])
            p = lib.reallocarray(old, n, 1)
            if not n:
                live.pop(index, None)
                self.assertFalse(p)
            elif p:
                self.assertEqual(c.string_at(p, min(n, len(data))), data[:n])
                c.memset(p, index, n)
                live[index] = p, bytes([index]) * n
            elif old:
                self.assertEqual(c.string_at(old, len(data)), data)
        for p, data in live.values():
            self.assertEqual(c.string_at(p, len(data)), data)
            lib.free(p)
        self.assertEqual(lib.page_count(), 0)

    def test_bytes(self):
        buf = c.create_string_buffer(b"abcdef")
        p = c.addressof(buf)
        self.sdk.memmove(p+1, p, 5)
        self.assertEqual(buf.value, b"aabcde")
        self.sdk.memmove(p, p+1, 5)
        self.assertEqual(buf.value, b"abcdee")
        self.assertGreater(self.sdk.memcmp(b"\xff", b"\x01", 1), 0)
        self.assertEqual(self.sdk.memcmp(b"ab", b"ac", 1), 0)

    def test_math(self):
        rng = random.Random(2026)
        cases = [0., -0., 1., -1., 2., 0.5, -0.5, 2**-149, 2**-126, 2**23, 2**127]
        cases.extend(struct.unpack("f", rng.randbytes(4))[0] for _ in range(10000))
        for x in cases:
            if not math.isfinite(x):
                continue
            self.assertEqual(self.sdk.fabsf(x), abs(x))
            self.assertEqual(self.sdk.floorf(x), math.floor(x))
            self.assertEqual(self.sdk.ceilf(x), math.ceil(x))
            self.assertEqual(self.sdk.sqrtf(abs(x)), c.c_float(math.sqrt(abs(x))).value)
            for actual, reference in [(self.sdk.sinf, math.sin), (self.sdk.cosf, math.cos)]:
                expected = c.c_float(reference(x)).value
                self.assertAlmostEqual(actual(x), expected, delta=abs(expected)*1.2e-7 + 2**-149)
        self.assertTrue(math.isnan(self.sdk.sqrtf(-1)))
        self.assertTrue(math.isnan(self.sdk.sinf(math.inf)))
        self.assertEqual(self.sdk.sqrtf(math.inf), math.inf)
        self.assertEqual(math.copysign(1, self.sdk.sqrtf(-0.0)), -1)
