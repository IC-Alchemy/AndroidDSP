#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
cmake -S . -B build/host -G Ninja -DRPDSP_ANDROID_TESTS=ON -DCMAKE_BUILD_TYPE=Release "$@"
cmake --build build/host
ctest --test-dir build/host --output-on-failure -C Release
