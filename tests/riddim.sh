#!/bin/sh
# Same headless acceptance locally and in CI. No platform SDK required.
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$ROOT"
OUT=$(mktemp -d)
trap 'rm -rf "$OUT"' EXIT HUP INT TERM
for test in tests/riddim_*.cpp; do
    "${CXX:-g++}" -std=c++17 -Wall -Wextra -Werror -pedantic \
        -pthread -fsanitize=undefined -fno-sanitize-recover=all "$test" -o "$OUT/test"
    "$OUT/test"
done
