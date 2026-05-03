#!/usr/bin/env bash
# ----------------------------------------------------------------------
# run_tests.sh — configure, build and run the test suite.
#
#   usage: scripts/run_tests.sh [preset]   (default: gcc-debug)
# ----------------------------------------------------------------------
set -euo pipefail
cd "$(dirname "$0")/.."

PRESET="${1:-gcc-debug}"
scripts/build.sh "${PRESET}"

echo ">>> running ctest (${PRESET})"
ctest --preset "${PRESET}" --output-on-failure
