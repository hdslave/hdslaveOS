# SPDX-License-Identifier: AGPL-3.0-only
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
TARGET = "build/test-recording-jobs"


class RecordingJobs(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        subprocess.run(["make", "-s", TARGET], cwd=ROOT, check=True)

    def run_job(self, mode):
        with tempfile.TemporaryDirectory() as card:
            subprocess.run([str(ROOT / TARGET), card, mode], cwd=ROOT, check=True, timeout=90)

    def test_song_take_attaches_through_edits_and_undo(self):
        self.run_job("song")

    def test_pad_flattens_keep_their_own_render_settings(self):
        self.run_job("flatten")
