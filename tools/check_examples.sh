#!/bin/sh
set -u

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
CXX="${CXX:-clang++}"
BUILD="$ROOT/examples/build"
SETTINGS="$ROOT/src/platform/a-shell_gtest"

command -v "$CXX" >/dev/null 2>&1 || { echo "ERROR: $CXX not found"; exit 1; }
rm -rf "$BUILD"
mkdir -p "$BUILD" || exit 1

for SOURCE in "$ROOT"/examples/*/*.cpp; do
    NAME=$(basename "$(dirname "$SOURCE")")
    echo "SDK example: $NAME"
    "$CXX" -std=c++17 -Wall -Wextra -Werror -pedantic -fsyntax-only \
        -I"$ROOT/src" -I"$SETTINGS" "$SOURCE" || exit 1
done

printf '%s\n' PASS >"$BUILD/examples.status"
echo "PocketOS SDK examples: PASS"
