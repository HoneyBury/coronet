#!/usr/bin/env bash
# ----------------------------------------------------------------------
# install_deps_ubuntu.sh — install all system packages required to build
# coronet on Ubuntu 22.04 / 24.04. Safe to run repeatedly.
# ----------------------------------------------------------------------
set -euo pipefail

SUDO="sudo"
if [[ "${EUID}" -eq 0 ]]; then
    SUDO=""
fi

${SUDO} apt-get update
${SUDO} apt-get install -y --no-install-recommends \
    build-essential \
    ca-certificates \
    cmake \
    ninja-build \
    git \
    pkg-config \
    python3 \
    python3-pip \
    clang \
    clang-tidy \
    clang-format \
    cppcheck \
    lcov \
    gcovr \
    doxygen \
    graphviz \
    valgrind \
    ccache

echo "done. gcc $(gcc --version | head -n1), cmake $(cmake --version | head -n1)"
