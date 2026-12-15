# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Kerem Kilic (Ellic Studio)
"""USB HOST's switches spaced out and the settings file safe from a hard reboot (issue 170), built for the host."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


class UsbHostTests(unittest.TestCase):
    def test_switches_rest_and_settings_reach_the_card(self):
        with tempfile.TemporaryDirectory() as temp:
            binary = Path(temp) / "usb_host"
            subprocess.run([os.environ.get("CXX", "c++"), "-std=c++17", "-O2", "-Wall", "-Wextra", "-Werror",
                            "-I" + str(ROOT / "src"), str(ROOT / "tests/usb_host.cpp"), "-o", str(binary)], check=True)
            result = subprocess.run([str(binary), temp], capture_output=True, text=True, timeout=60)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn("usb host ok", result.stdout)


if __name__ == "__main__":
    unittest.main()
