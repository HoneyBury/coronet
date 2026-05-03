#!/usr/bin/env bash
# ----------------------------------------------------------------------
# build.sh — convenience wrapper around CMake presets.
#
#   usage: scripts/build.sh [preset]   (default: gcc-debug)
# ----------------------------------------------------------------------
set -euo pipefail
cd "$(dirname "$0")/.."

PRESET="${1:-gcc-debug}"
echo ">>> configuring preset: ${PRESET}"
cmake --preset "${PRESET}"
echo ">>> building preset: ${PRESET}"
cmake --build --preset "${PRESET}" --parallel
