# SPDX-License-Identifier: AGPL-3.0-only
"""hdslaveOS: the pinned archives unpack on the build image's Python too, which has no tarfile extraction filter."""
import importlib.util
import io
from pathlib import Path
import tarfile
import tempfile
import unittest
from unittest import mock

ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location("melodee_dependencies", ROOT / "src/melodee/dependencies.py")
DEPENDENCIES = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(DEPENDENCIES)


def archive():
    data = io.BytesIO()
    with tarfile.open(fileobj=data, mode="w") as tar:
        for name in ("top/a.txt", "top/b.txt"):
            info = tarfile.TarInfo(name)
            info.size = len(name)
            tar.addfile(info, io.BytesIO(name.encode()))
    data.seek(0)
    return tarfile.open(fileobj=data)


class Unpack(unittest.TestCase):
    def names(self, folder):
        return sorted(str(p.relative_to(folder)) for p in Path(folder).rglob("*") if p.is_file())

    def test_on_this_python(self):
        with tempfile.TemporaryDirectory() as folder, archive() as tar:
            DEPENDENCIES.unpack(tar, folder)
            self.assertEqual(self.names(folder), ["top/a.txt", "top/b.txt"])

    def test_members_alone(self):
        with tempfile.TemporaryDirectory() as folder, archive() as tar:
            DEPENDENCIES.unpack(tar, folder, [m for m in tar.getmembers() if m.name.endswith("b.txt")])
            self.assertEqual(self.names(folder), ["top/b.txt"])

    def test_a_python_without_filters_is_not_given_one(self):
        class Old:
            def extractall(self, path=".", members=None, *, numeric_owner=False):
                self.path = path

        old = Old()
        with mock.patch.object(DEPENDENCIES, "tarfile", mock.Mock(spec=["open"])):
            DEPENDENCIES.unpack(old, "there")
        self.assertEqual(old.path, "there")


if __name__ == "__main__":
    unittest.main()
