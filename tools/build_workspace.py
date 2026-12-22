# SPDX-License-Identifier: AGPL-3.0-only
"""Transfer the build's sources and finished artifacts without a host bind mount."""

import fcntl
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tarfile

ROOT = Path(__file__).resolve().parents[1]


def source():
    with tarfile.open(fileobj=sys.stdout.buffer, mode="w|") as archive:
        for checkout in (ROOT, ROOT / "base", ROOT / "core", ROOT / "sdk" / "sample-plugin-sdk"):
            names = subprocess.check_output(
                ["git", "ls-files", "-z", "--cached", "--others", "--exclude-standard"], cwd=checkout
            )
            for name in sorted(set(names.split(b"\0")) - {b""}):
                path = checkout / os.fsdecode(name)
                if path.is_symlink() or path.is_file():
                    archive.add(path, arcname=str(path.relative_to(ROOT)), recursive=False)


def stage(output):
    from make_release import dependency_licenses

    build = ROOT / "build"
    (output / "stems").mkdir(parents=True)
    for name in ("melodee", "melodee.release", "stems/melodee-stems", "stems/spleeter-4stems.f16"):
        shutil.copy2(build / name, output / name)
    for name in ("melodee-preview", "stems/licenses", "notes", "iphone"):
        shutil.copytree(build / name, output / name)
    for name, data in dependency_licenses().items():
        target = output / "release-licenses" / name
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(data)


def publish(staged):
    build = ROOT / "build"
    for name in ("melodee", "melodee.release", "stems/melodee-stems", "stems/spleeter-4stems.f16",
                 "notes/melodee-notes", "notes/libonnxruntime.so.1", "notes/guitar.onnx", "notes/piano.onnx",
                 "iphone/usbmuxd", "iphone/iphone-link"):
        if not (staged / name).is_file():
            raise RuntimeError(f"Build export is missing {name}")
    # Publish complete files atomically and keep concurrent exports from interleaving.
    with (build / ".export.lock").open("a") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        for path in sorted(staged.rglob("*")):
            if path.is_file():
                target = build / path.relative_to(staged)
                target.parent.mkdir(parents=True, exist_ok=True)
                path.replace(target)


if __name__ == "__main__":
    action = sys.argv[1]
    if action == "source":
        source()
    elif action == "stage":
        stage(Path(sys.argv[2]))
    elif action == "publish":
        publish(Path(sys.argv[2]))
    else:
        raise SystemExit(f"Unknown build workspace action {action}")
