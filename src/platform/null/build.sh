#!/bin/sh
# Minimal, always-buildable PocketOS NULL target.

set -u
TARGET_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ROOT=$(CDPATH= cd -- "$TARGET_DIR/../../.." && pwd)
CXX="${CXX:-clang++}"
BUILD="$TARGET_DIR/build"
COMMON="-std=c++17 -Wall -Wextra -Werror -Wno-unused-command-line-argument -pedantic -O0 -g -I$ROOT/src -I$ROOT/tests -I$TARGET_DIR"

fail(){ echo; echo "ERROR [$1]: $2"; exit 1; }
command -v "$CXX" >/dev/null 2>&1 || fail preflight "$CXX not found"
TARGET_TRIPLE=$($CXX -dumpmachine 2>/dev/null || echo unknown)
RELOC_EXTRA=""; case "$TARGET_TRIPLE" in *linux*|*darwin*) RELOC_EXTRA="-no-pie";; esac

echo "PocketOS target: null"
echo "Compiler: $CXX"
echo "Settings: $TARGET_DIR/pocket_os_settings.h"

. "$ROOT/src/sources.sh"
CORE_SOURCES="$POCKETOS_ALL_SOURCES"

rm -rf "$BUILD"; mkdir -p "$BUILD/obj/core" "$BUILD/obj/apps" "$BUILD/obj/platform" || fail mkdir build
CORE_OBJECTS=""; i=0
for src in $CORE_SOURCES; do
    i=$((i+1)); obj="$BUILD/obj/core/$i.o"
    # shellcheck disable=SC2086
    $CXX $COMMON -c "$src" -o "$obj" || fail compile "$src"
    CORE_OBJECTS="$CORE_OBJECTS $obj"
done
# shellcheck disable=SC2086
$CXX $COMMON -c "$ROOT/src/apps/pocket_os_apps.cpp" -o "$BUILD/obj/apps/apps.o" || fail compile apps
# shellcheck disable=SC2086
$CXX $COMMON -c "$TARGET_DIR/pocket_os_platform_null.cpp" -o "$BUILD/obj/platform/platform.o" || fail compile platform
# shellcheck disable=SC2086
$CXX -nostdlib $RELOC_EXTRA -Wl,-r $CORE_OBJECTS -o "$BUILD/pocket_os.o" || fail library core
cp "$BUILD/obj/apps/apps.o" "$BUILD/pocket_os_apps.o"
cp "$BUILD/obj/platform/platform.o" "$BUILD/pocket_os_platform.o"
# shellcheck disable=SC2086
$CXX $COMMON "$ROOT/tests/pocket_os_null_test.cpp" "$BUILD/pocket_os.o" "$BUILD/pocket_os_apps.o" "$BUILD/pocket_os_platform.o" -o "$BUILD/null_smoke" || fail link smoke
"$BUILD/null_smoke" || fail smoke run

echo "PocketOS target null: PASS"
echo "Libraries: $BUILD/pocket_os.o $BUILD/pocket_os_platform.o $BUILD/pocket_os_apps.o"
