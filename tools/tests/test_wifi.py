"""Test host Wi-Fi permissions without reading or changing the host network."""

from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

from tools import wifi


class WifiTests(unittest.TestCase):
    uuid = "12345678-1234-1234-1234-123456789abc"

    @patch("builtins.print")
    def test_prompt(self, output):
        for answers, expected in [(["1"], "current"), (["2", self.uuid], self.uuid),
                                  ([self.uuid], self.uuid), (["3"], "readonly")]:
            with patch("builtins.input", side_effect=answers):
                self.assertEqual(wifi.choose("ask"), expected)
        with self.assertRaises(ValueError):
            wifi.choose("not-a-uuid")

    @patch("tools.wifi.nmcli")
    def test_active_profile(self, nmcli):
        nmcli.return_value = f"ethernet:ignored\n802-11-wireless:{self.uuid}"
        self.assertEqual(wifi.current_profile(), self.uuid)
        nmcli.return_value = "vpn:ignored"
        with self.assertRaisesRegex(ValueError, "No active"):
            wifi.current_profile()
        nmcli.return_value = f"wifi:{self.uuid}\nwifi:11111111-1111-1111-1111-111111111111"
        with self.assertRaisesRegex(ValueError, "Multiple"):
            wifi.current_profile()

    def test_build_settings_are_bound_to_one_image(self):
        with TemporaryDirectory() as directory, patch.object(wifi, "BUILD", Path(directory)):
            image = Path(directory) / "system.ext2"
            image.write_bytes(b"guest")
            for choice in ("current", self.uuid, "readonly", "off"):
                wifi.save_choice(image, choice)
                self.assertEqual(wifi.saved_choice(image), choice)
            wifi.save_choice(image, self.uuid)
            image.write_bytes(b"replacement")
            self.assertEqual(wifi.saved_choice(image), "off")

    @patch("tools.wifi.nmcli")
    def test_read_only(self, nmcli):
        for op in (b"C", b"?", b"connect arbitrary"):
            with self.assertRaises(ValueError):
                wifi.request(op, None)
        nmcli.assert_not_called()

    @patch("tools.wifi.nmcli")
    def test_saved_wifi_only(self, nmcli):
        uuid = "12345678-1234-1234-1234-123456789abc"
        nmcli.return_value = "802-3-ethernet"
        with self.assertRaises(ValueError):
            wifi.check_profile(uuid)
        nmcli.return_value = "802-11-wireless"
        wifi.request(b"C", wifi.check_profile(uuid))
        nmcli.assert_called_with("--wait", "0", "connection", "up", "uuid", uuid)

    @patch("tools.wifi.nmcli")
    def test_only_wifi_devices(self, nmcli):
        nmcli.side_effect = ["enabled", "wifi:wlan0:connected:Home\nethernet:eth0:connected:Office"]
        status = wifi.request(b"S", None)
        self.assertIn("Home", status)
        self.assertNotIn("Office", status)


if __name__ == "__main__":
    unittest.main()
