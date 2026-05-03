#!/usr/bin/env bash
# ----------------------------------------------------------------------
# lint.sh — run clang-tidy against the existing compile_commands.json.
# ----------------------------------------------------------------------
set -euo pipefail
cd "$(dirname "$0")/.."

BUILD_DIR="${BUILD_DIR:-build/clang-debug}"
if [[ ! -f "${BUILD_DIR}/compile_commands.json" ]]; then
    echo "error: configure a preset first (e.g. 'scripts/build.sh clang-debug')" >&2
    exit 1
fi

mapfile -d '' FILES < <(find include src \
    -type f \( -name '*.hpp' -o -name '*.cpp' \) -print0)

echo ">>> clang-tidy over ${#FILES[@]} files (build: ${BUILD_DIR})"
clang-tidy -p "${BUILD_DIR}" --quiet --use-color "${FILES[@]}"
