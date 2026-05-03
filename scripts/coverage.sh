#!/usr/bin/env bash
# ----------------------------------------------------------------------
# coverage.sh — produce an HTML coverage report in build/coverage/coverage_report.
# ----------------------------------------------------------------------
set -euo pipefail
cd "$(dirname "$0")/.."

cmake --preset coverage
cmake --build --preset coverage --parallel
ctest --preset coverage --output-on-failure || true
cmake --build build/coverage --target coverage
echo "report: build/coverage/coverage_report/index.html"
