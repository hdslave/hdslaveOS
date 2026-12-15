# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Kerem Kilic (Ellic Studio)
"""The Move layer's controls map: docs/MOVE_CONTROLS.md against src/melodee/move/bindings.*, row for row, built for the host."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


class MoveControlsTests(unittest.TestCase):
    def test_the_doc_and_the_table_agree(self):
        with tempfile.TemporaryDirectory() as temp:
            binary = Path(temp) / "move_controls"
            subprocess.run([os.environ.get("CXX", "c++"), "-std=c++17", "-O1", "-Wall", "-Wextra", "-Werror",
                            "-I" + str(ROOT / "src"), "-I" + str(ROOT / "base/src"), str(ROOT / "tests/move_controls.cpp"),
                            str(ROOT / "src/melodee/move/bindings.cpp"), "-o", str(binary)], check=True)
            result = subprocess.run([str(binary), str(ROOT / "docs/MOVE_CONTROLS.md")], capture_output=True, text=True, timeout=120)
            self.assertEqual(result.returncode, 0, result.stdout[-3000:] + result.stderr[-3000:])


if __name__ == "__main__":
    unittest.main()
