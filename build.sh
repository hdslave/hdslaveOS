#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Kerem Kilic (Ellic Studio)
# Build Melodee for the MPC Sample (linux/arm64) in its build image (the base's
# plus tools/plugin_support/Dockerfile),
# and the stem separator, the note program and the iPhone's programs beside it (make stems, tools/stems/build.py; make
# notes, tools/notes/build.py; make iphone, tools/iphone/build.py),
# then run the tests (tools/run_tests.py), the sound self-test, the monkey test (random hands on every
# control, src/melodee/monkey.cpp), the Move jobs and the note-program check, the page previews, the MPC's and Ableton
# Move's (build/melodee-move-preview) (and that the HDSLAVE flare decodes), the boot film
# (it fails when its frames do not decode) and the screensaver (it fails when the
# hdslaveOS name does not draw).
set -euo pipefail
cd "$(dirname "$0")"
[ -f base/base.mk ] && [ -f core/core.mk ] && [ -f sdk/sample-plugin-sdk/include/sample_screen.h ] || git submodule update --init
# The version the Credits page shows: ./release.sh names it, else git describe.
MELODEE_VERSION=$(printf %s "${MELODEE_VERSION:-$(git describe --tags --always --dirty 2>/dev/null || echo dev)}" | tr -cd 'A-Za-z0-9._+-')
export MELODEE_VERSION
sha() { if command -v sha256sum >/dev/null; then sha256sum; else shasum -a 256; fi | cut -c1-64; }
# An image is built again only when its Dockerfile (or the base's, under Melodee's) changed: the hash is the image's
# label. (Built every time, the base image got a new digest each run and Melodee's apt-get ran again, a minute.)
image() {
    if [ "$(docker image inspect -f '{{index .Config.Labels "melodee.dockerfile"}}' "$1" 2>/dev/null)" != "$2" ]; then
        docker build --platform linux/arm64 --label "melodee.dockerfile=$2" -t "$1" "$3"
    fi
}
BASE_IMAGE=$(sha < base/tools/Dockerfile)
image sample-base-builder "$BASE_IMAGE" base/tools
# Melodee's own image on top: the plug-in support pack's cross compiler and GUI libraries.
image melodee-builder "$(cat base/tools/Dockerfile tools/plugin_support/Dockerfile | sha)" tools/plugin_support

container=
stage=
cleanup() {
    if [[ -n "$container" ]]; then docker rm -f -v "$container" >/dev/null || true; fi
    if [[ -n "$stage" ]]; then rm -rf "$stage"; fi
}
trap cleanup EXIT
trap 'exit 130' INT
trap 'exit 143' TERM

# The engine tests keep whole projects on the stack: more than the 8 MB a container gets by default.
container=$(docker create --platform linux/arm64 --ulimit stack=268435456:268435456 \
    -e MELODEE_VERSION melodee-builder sh -ec '
    python3 tools/dependencies.py
    make -j$(nproc)
    make stems
    make notes
    make iphone
    python3 tools/run_tests.py
    build/melodee --self-test build/test.wav
    build/melodee --melodee-monkey
    build/melodee --melodee-move-jobs
    build/melodee --melodee-record-notes
    mkdir -p build/melodee-preview build/melodee-move-preview build/boot build/saver
    build/melodee --melodee-preview build/melodee-preview
    build/melodee --melodee-move-preview build/melodee-move-preview
    build/melodee --melodee-boot build/boot
    build/melodee --melodee-saver build/saver
    strip -o build/melodee.release build/melodee
    build/melodee.release --self-test build/release-test.wav
    python3 tools/build_workspace.py stage /artifacts
')

# Stream a source snapshot over Docker's API, including local edits and both submodules.
python3 -B tools/build_workspace.py source | docker cp - "$container:/work"
docker start -a "$container"

mkdir -p build
stage=$(mktemp -d build/.export.XXXXXXXX)
docker cp "$container:/artifacts/." "$stage"
python3 -B tools/build_workspace.py publish "$stage"
