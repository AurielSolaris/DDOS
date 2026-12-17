"""Check selection and dependencies without fetching or compiling ports."""

import argparse
import unittest
from pathlib import Path
from tempfile import TemporaryDirectory
from unittest.mock import patch

from tools import build_features as features, wifi


class FeatureTests(unittest.TestCase):
    def setUp(self):
        temp = TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        build = patch.object(features, "BUILD", self.root)
        build.start()
        self.addCleanup(build.stop)
        self.parser = argparse.ArgumentParser()
        features.add_options(self.parser)
        wifi.add_options(self.parser)

    def populate(self, scripts):
        for port, script in features.PORTS.items():
            if script in scripts:
                path = self.root / port
                if port in features.DIRECTORIES:
                    path.mkdir(exist_ok=True)
                    for program in features.DIRECTORIES[port]:
                        (path / program).touch()
                else:
                    path.write_bytes(b"edos.net\0DnsQueryA\0IcmpSendEcho\0IcmpReceive\0")

    def test_all(self):
        args = self.parser.parse_args(["--all", "--wifi", "current"])
        with patch.object(features, "build_missing", side_effect=self.populate) as build:
            result = features.resolve(args)
        self.assertEqual(set(result), {name.replace("-", "_") for name in features.PORTS})
        self.assertEqual(list(build.call_args.args[0]), list(dict.fromkeys(features.PORTS.values())))
        self.assertEqual(args.wifi, "current")

    def test_chaining_and_override(self):
        self.populate(["htop", "busybox"])
        custom = self.root / "custom"
        custom.touch()
        args = self.parser.parse_args(["--lua", "--runit", "--busybox", str(custom), "--cfdisk"])
        with patch.object(features, "build_missing", side_effect=self.populate):
            result = features.resolve(args)
        self.assertEqual(set(result), {"busybox", "runit", "lua", "luac", "cfdisk", "auto_part"})
        self.assertEqual(result["busybox"], custom)

    def test_discovery_and_required_paths(self):
        self.populate(["dosvm"])
        self.assertEqual(features.resolve(self.parser.parse_args([])), {"dosvm": self.root / "dosvm"})
        with self.assertRaisesRegex(ValueError, "--htop"):
            features.resolve(self.parser.parse_args(["--htop", str(self.root / "missing")]))

    def test_runit_dependency(self):
        with patch.object(features, "build_missing", side_effect=self.populate):
            result = features.resolve(self.parser.parse_args(["--runit"]))
        self.assertEqual(set(result), {"runit", "busybox"})
