#!/bin/sh
# Compile and run PocketOS end-to-end platform acceptance profiles.

set -u

HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ROOT=$(CDPATH= cd -- "$HERE/.." && pwd)
BUILD="$HERE/build"
CXX="${CXX:-clang++}"
SANITIZER_FLAGS=""
if [ "${1:-}" = "--sanitize" ]; then
    SANITIZER_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer"
    BUILD="$HERE/build-sanitize"
    ASAN_OPTIONS="detect_leaks=0:halt_on_error=1"
    UBSAN_OPTIONS="halt_on_error=1:print_stacktrace=1"
    export ASAN_OPTIONS UBSAN_OPTIONS
    shift
fi
[ "$#" -eq 0 ] || { echo "ERROR [acceptance]: unknown arguments: $*"; exit 2; }
COMMON="-std=c++17 -Wall -Wextra -Werror -pedantic -O0 -g $SANITIZER_FLAGS -I$ROOT -I$ROOT/src"

fail() { echo "ERROR [acceptance]: $1"; exit 1; }
command -v "$CXX" >/dev/null 2>&1 || fail "$CXX not found"
rm -rf "$BUILD" || fail "cannot clean build directory"
mkdir -p "$BUILD" || fail "cannot create build directory"

CORE_SOURCES="\
$ROOT/src/core/registry.cpp \
$ROOT/src/core/graphics.cpp \
$ROOT/src/core/performance.cpp \
$ROOT/src/core/logging.cpp \
$ROOT/src/core/contexts.cpp \
$ROOT/src/core/context.cpp $ROOT/src/runtime/application_abi.cpp $ROOT/src/vm/vm.cpp \
$ROOT/src/core/animation.cpp \
$ROOT/src/core/boot.cpp \
$ROOT/src/core/gui.cpp \
$ROOT/src/core/gui_objects.cpp \
$ROOT/src/core/shell.cpp \
$ROOT/src/core/repl.cpp \
$ROOT/src/core/bridge.cpp \
$ROOT/src/core/pocket_os.cpp \
$ROOT/src/resources/resources.cpp"

DRIVER_SOURCES="\
$ROOT/src/drivers/video.cpp \
$ROOT/src/drivers/audio.cpp \
$ROOT/src/drivers/input.cpp \
$ROOT/src/drivers/sensors.cpp \
$ROOT/src/drivers/storage.cpp \
$ROOT/src/drivers/network.cpp \
$ROOT/src/drivers/serial.cpp \
$ROOT/src/drivers/register.cpp"

SERVICE_SOURCES="\
$ROOT/src/services/video.cpp \
$ROOT/src/services/datetime.cpp \
$ROOT/src/services/orientation.cpp \
$ROOT/src/services/power.cpp \
$ROOT/src/services/storage.cpp \
$ROOT/src/services/network.cpp \
$ROOT/src/services/audio.cpp \
$ROOT/src/services/theme.cpp \
$ROOT/src/services/logging.cpp \
$ROOT/src/services/input.cpp \
$ROOT/src/services/register.cpp"

echo "[1/3] compile full display acceptance image"
# shellcheck disable=SC2086
$CXX $COMMON -I"$HERE/full" -DPOCKET_OS_SOURCE_ROOT=\"$ROOT\" \
    -DPOCKET_OS_ACCEPTANCE_BUILD=\"$BUILD\" $CORE_SOURCES $DRIVER_SOURCES \
    $SERVICE_SOURCES "$ROOT/src/apps/pocket_os_apps.cpp" \
    "$ROOT/examples/01_hello_world/hello_world.cpp" \
    "$HERE/display_acceptance.cpp" -o "$BUILD/display_acceptance" \
    || fail "display image did not compile"

echo "[2/3] run native display profiles"
for PROFILE in \
    mono_128x64_2btn \
    epaper_250x122_4btn \
    rgb565_448x368_2btn \
    rgb565_800x480_8btn \
    rgb888_1280x800_32btn; do
    "$BUILD/display_acceptance" "$PROFILE" || fail "$PROFILE"
done

echo "[3/3] compile and run serial-only image"
# shellcheck disable=SC2086
$CXX $COMMON -I"$HERE/serial_only" -DPOCKET_OS_SOURCE_ROOT=\"$ROOT\" \
    $CORE_SOURCES \
    "$ROOT/src/drivers/serial.cpp" \
    "$ROOT/src/drivers/register.cpp" \
    "$ROOT/src/services/logging.cpp" \
    "$ROOT/src/services/register.cpp" \
    "$ROOT/src/apps/pocket_os_apps.cpp" \
    "$HERE/serial_acceptance.cpp" -o "$BUILD/serial_acceptance" \
    || fail "serial-only image did not compile"
"$BUILD/serial_acceptance" || fail "serial-only profile"

echo "PocketOS acceptance: PASS"
