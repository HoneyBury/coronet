#!/usr/bin/env bash
# ----------------------------------------------------------------------
# format.sh — run clang-format over the tree. Pass --check to dry-run.
# ----------------------------------------------------------------------
set -euo pipefail
cd "$(dirname "$0")/.."

MODE="${1:-apply}"

mapfile -d '' FILES < <(find include src tests benchmarks examples \
    -type f \( -name '*.hpp' -o -name '*.cpp' -o -name '*.h' -o -name '*.cc' \) \
    -print0)

if [[ "${MODE}" == "--check" ]]; then
    echo ">>> clang-format dry-run on ${#FILES[@]} files"
    clang-format --dry-run --Werror "${FILES[@]}"
else
    echo ">>> clang-format -i on ${#FILES[@]} files"
    clang-format -i "${FILES[@]}"
fi
