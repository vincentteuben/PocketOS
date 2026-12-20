#!/bin/sh
# PocketOS desktop SDL target for Linux, macOS and Windows (MSYS2/MinGW).
#
# Usage:
#   sh build.sh            build and launch
#   sh build.sh --no-run   build only
#
# SDL2 is loaded dynamically by platform_sdl.cpp; development headers are not
# required.  Ubuntu package needed at runtime: libsdl2-2.0-0.

set -u

TARGET_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ROOT=$(CDPATH= cd -- "$TARGET_DIR/../../.." && pwd)
CXX="${CXX:-clang++}"
HOST_OS=$(uname -s 2>/dev/null || echo Unknown)
BUILD="$TARGET_DIR/build"
COMMON="-std=c++17 -Wall -Wextra -Werror -pedantic -O2 -g -I$ROOT/src -I$TARGET_DIR"
RELOC="-nostdlib -no-pie -Wl,-r"
RUN=1
[ "${1:-}" = "--no-run" ] && RUN=0
LINK_LIBS="-ldl"
EXE="PocketOS"
case "$HOST_OS" in
    Darwin) LINK_LIBS="" ;;
    MINGW*|MSYS*|CYGWIN*) LINK_LIBS="-lws2_32"; EXE="PocketOS.exe" ;;
esac

fail(){ echo; echo "ERROR [$1]: $2"; exit 1; }
command -v "$CXX" >/dev/null 2>&1 || fail preflight "$CXX not found"

. "$ROOT/src/sources.sh"
CORE_SOURCES="$POCKETOS_ALL_SOURCES"

APP_SRC="$ROOT/src/apps/pocket_os_apps.cpp"
PLATFORM_SRC="$TARGET_DIR/platform_sdl.cpp"
MAIN_SRC="$ROOT/src/main.cpp"

printf '%s\n' "PocketOS target: desktop_sdl ($HOST_OS)" \
              "Display: 368x448 RGB565" \
              "Compiler: $CXX" \
              "Settings: $TARGET_DIR/pocket_os_settings.h" \
              ""

rm -rf "$BUILD"
mkdir -p "$BUILD/obj/core" "$BUILD/obj/apps" "$BUILD/obj/platform" "$BUILD/obj/main" || fail mkdir build

printf '%s\n' "[1/4] compile PocketOS"
CORE_OBJECTS=""; i=0
for src in $CORE_SOURCES; do
    i=$((i+1)); obj="$BUILD/obj/core/$i.o"
    echo "  core[$i] $(basename "$src")"
    # shellcheck disable=SC2086
    $CXX $COMMON -c "$src" -o "$obj" || fail compile "$src"
    CORE_OBJECTS="$CORE_OBJECTS $obj"
done
# shellcheck disable=SC2086
$CXX $COMMON -c "$APP_SRC" -o "$BUILD/obj/apps/apps.o" || fail compile apps
# shellcheck disable=SC2086
$CXX $COMMON -c "$PLATFORM_SRC" -o "$BUILD/obj/platform/platform.o" || fail compile platform_sdl.cpp
# shellcheck disable=SC2086
$CXX $COMMON -c "$MAIN_SRC" -o "$BUILD/obj/main/main.o" || fail compile main.cpp

printf '%s\n' "[2/4] build libraries"
# shellcheck disable=SC2086
$CXX $RELOC $CORE_OBJECTS -o "$BUILD/pocket_os.o" || fail library pocket_os.o
cp "$BUILD/obj/apps/apps.o" "$BUILD/pocket_os_apps.o" || fail library apps
cp "$BUILD/obj/platform/platform.o" "$BUILD/pocket_os_platform.o" || fail library platform

printf '%s\n' "[3/4] link desktop executable"
$CXX "$BUILD/obj/main/main.o" "$BUILD/pocket_os.o" "$BUILD/pocket_os_apps.o" "$BUILD/pocket_os_platform.o" \
    $LINK_LIBS -o "$BUILD/$EXE" || fail link PocketOS

echo "PocketOS desktop SDL build: PASS"
echo "Executable: $BUILD/$EXE"
echo

if [ "$RUN" -eq 1 ]; then
    echo "[4/4] launching PocketOS display and REPL windows..."
    echo "Close either SDL window or press ESC/Q in the device window to stop PocketOS."
    echo
    "$BUILD/$EXE"
else
    echo "[4/4] launch skipped (--no-run)"
fi
