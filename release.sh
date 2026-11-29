#!/bin/sh
# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Kerem Kilic (Ellic Studio)
# Build, strip and package a Melodee release: ./release.sh v0.1.0-alpha.1
# writes dist/Melodee-MPC-Sample-<version>.zip and its .sha256.
set -eu
cd "$(dirname "$0")"
[ $# -ge 1 ] || { echo "usage: ./release.sh VERSION [--allow-dirty]" >&2; exit 2; }
MELODEE_VERSION=$1 ./build.sh
python3 -B tools/make_release.py "$@"
