#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
cd "$ROOT"
if [ "${1:-}" = fast ]; then
    shift
    exec sh tests/fast/build.sh "$@"
fi
if [ "${1:-}" = tab5 ]; then
    shift
    exec sh src/platform/tab5_native/build.sh "$@"
fi
if [ "${1:-}" = linux-console ] || [ "${1:-}" = linux_console ]; then
    shift
    exec sh src/platform/linux_console/build.sh "$@"
fi
if [ "${1:-}" = raith-windows ]; then
    exec sh src/platform/raith_windows/build.sh "${2:-run}"
fi
if [ "${1:-}" = raith-linux-xl ]; then
    export RAITH_HOST_WIDTH=1920 RAITH_HOST_HEIGHT=1080
    shift
    exec sh src/platform/raith_linux/build.sh "$@"
fi
if [ "${1:-}" = raith-linux ]; then
    shift
    exec sh src/platform/raith_linux/build.sh "$@"
fi
if [ "${1:-}" = raith-null ]; then
    exec sh src/platform/raith_null/build.sh
fi
if [ "${1:-}" = rv32-budget ]; then
    shift
    exec sh src/platform/rv32_budget/build.sh "$@"
fi
if [ "${1:-}" = atum ]; then
    exec sh src/platform/atum/build.sh "${2:-spark}"
fi
CXX=${CXX:-clang++}
TARGET=src/platform/linux_sdl
ROOT=.
. ./src/sources.sh
mkdir -p build
"$CXX" -std=c++17 -O2 -Wall -Wextra -Werror -pedantic -Isrc -I"$TARGET" \
    $POCKETOS_ALL_SOURCES $POCKETOS_APP_SOURCES "$TARGET/platform_sdl.cpp" src/main.cpp \
    -ldl -o build/PocketOS
printf '%s\n' 'PocketOS build: PASS (build/PocketOS)'
