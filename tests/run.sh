#!/usr/bin/env bash
# Build and run the Linux-runnable unit tests (no JUCE / Rubber Band needed).
set -euo pipefail
cd "$(dirname "$0")/.."
CXX="${CXX:-g++}"
out="$(mktemp -d)"; trap 'rm -rf "$out"' EXIT
"$CXX" -std=c++17 -Wall -Wextra -O1 tests/test_logic.cpp -o "$out/test_logic"
"$out/test_logic"
