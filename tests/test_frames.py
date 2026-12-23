# SPDX-License-Identifier: AGPL-3.0-only
"""build/melodee's --melodee-frames (src/melodee/tools.cpp), which measures the screen thread's frames and draws a
number from all that was drawn: with light snapshots (Shell::snapshot()) most frames must be light, and draw what whole
ones draw. Runs where build/melodee runs: aarch64 Linux (make in melodee-builder)."""
import os
from pathlib import Path
import platform
import re
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


@unittest.skipUnless(platform.system() == "Linux" and platform.machine() == "aarch64" and (ROOT / "build/melodee").is_file(),
                     "build/melodee runs on aarch64 Linux")
class FramesTests(unittest.TestCase):
    def test_light_snapshots_draw_what_whole_ones_do(self):
        count = 60
        for page, track in ((0, 0), (0, 3), (5, 3)):
            seen = {}
            for light in (1, 0):
                with tempfile.TemporaryDirectory() as home:
                    result = subprocess.run([str(ROOT / "build/melodee"), "--melodee-frames", str(count), str(page), str(track), "1", "3", str(light)],
                                            capture_output=True, text=True, timeout=300, env={**os.environ, "HOME": home})
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                line = re.search(r"whole=(\d+) .*seen=([0-9a-f]{16})", result.stdout)
                self.assertIsNotNone(line, result.stdout)
                seen[light] = line[2]
                with self.subTest(page=page, track=track, light=light):
                    if light:
                        self.assertLess(int(line[1]), count // 4)  # one at the start and one every half second
                    else:
                        self.assertEqual(int(line[1]), count)
            self.assertEqual(seen[1], seen[0], f"page {page}, track {track}")


if __name__ == "__main__":
    unittest.main()
