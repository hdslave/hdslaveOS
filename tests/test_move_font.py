# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Kerem Kilic (Ellic Studio)
"""The Move screen's bitmap face is Melodee Pixel as tools/gen_move_font.py writes it."""
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))

import gen_move_font  # noqa: E402


class MoveFontTests(unittest.TestCase):
    def test_table_is_the_face(self):
        self.assertEqual(gen_move_font.OUT.read_text(), gen_move_font.source(),
                         "run tools/gen_move_font.py after changing src/melodee/ui/fonts/melodee_pixel.txt")


if __name__ == "__main__":
    unittest.main()
