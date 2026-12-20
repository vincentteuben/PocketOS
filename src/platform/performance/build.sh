#!/bin/sh
# Optimized hosted target for the benchmark suite shared with the PERF app.

set -u

TARGET_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ROOT=$(CDPATH= cd -- "$TARGET_DIR/../../.." && pwd)
CXX="${CXX:-clang++}"
BUILD="$TARGET_DIR/build"
COMMON="-std=c++17 -Wall -Wextra -Werror -pedantic -O2 -DNDEBUG -I$ROOT/src -I$TARGET_DIR"

fail() { echo; echo "ERROR [$1]: $2"; exit 1; }
command -v "$CXX" >/dev/null 2>&1 || fail preflight "$CXX not found"

echo "PocketOS target: performance"
echo "Compiler: $CXX"
echo "Optimization: -O2"
rm -rf "$BUILD"
mkdir -p "$BUILD" || fail mkdir "$BUILD"

echo "[1/2] compile benchmark target"
# shellcheck disable=SC2086
$CXX $COMMON \
    "$ROOT/src/core/registry.cpp" \
    "$ROOT/src/core/graphics.cpp" \
    "$ROOT/src/core/performance.cpp" \
    "$ROOT/src/resources/resources.cpp" \
    "$TARGET_DIR/main.cpp" -o "$BUILD/PocketOSPerformance" \
    || fail compile PocketOSPerformance

echo "[2/2] execute benchmark suite"
"$BUILD/PocketOSPerformance" > "$BUILD/performance.txt" \
    || fail benchmark "suite failed"
[ -s "$BUILD/performance.txt" ] || fail benchmark "empty report"
cat "$BUILD/performance.txt" || fail benchmark "cannot print report"
echo
echo "PocketOS target performance: PASS"
echo "Report: $BUILD/performance.txt"
