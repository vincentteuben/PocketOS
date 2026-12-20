#!/bin/sh
set -u

TARGET_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ROOT=$(CDPATH= cd -- "$TARGET_DIR/../../.." && pwd)
CXX="${CXX:-clang++}"
BUILD="$TARGET_DIR/build"
COMMON="-std=c++17 -Wall -Wextra -Werror -Wno-unused-command-line-argument -pedantic -O0 -g -DPOCKETOS_INTERNAL_ABI=1 -I$ROOT/src -I$ROOT/tests -I$TARGET_DIR"

SOURCES="\
$ROOT/src/core/registry.cpp $ROOT/src/core/graphics.cpp $ROOT/src/core/logging.cpp \
$ROOT/src/core/contexts.cpp $ROOT/src/core/context.cpp $ROOT/src/runtime/application_abi.cpp $ROOT/src/vm/vm.cpp $ROOT/src/core/animation.cpp $ROOT/src/core/boot.cpp \
$ROOT/src/core/gui.cpp $ROOT/src/core/gui_objects.cpp $ROOT/src/core/shell.cpp $ROOT/src/core/repl.cpp \
$ROOT/src/core/bridge.cpp $ROOT/src/core/pocket_os.cpp $ROOT/src/resources/resources.cpp \
$ROOT/src/drivers/video.cpp $ROOT/src/drivers/serial.cpp $ROOT/src/drivers/register.cpp \
$ROOT/src/services/video.cpp $ROOT/src/services/theme.cpp $ROOT/src/services/register.cpp \
$ROOT/src/apps/pocket_os_apps.cpp $ROOT/src/platform/null/pocket_os_platform_null.cpp \
$ROOT/tests/pocket_os_kiosk_test.cpp"

command -v "$CXX" >/dev/null 2>&1 || { echo "ERROR: $CXX not found"; exit 1; }
rm -rf "$BUILD"
mkdir -p "$BUILD" || exit 1
# shellcheck disable=SC2086
$CXX $COMMON $SOURCES -o "$BUILD/kiosk_smoke" || exit 1
"$BUILD/kiosk_smoke" || exit 1
printf '%s\n' PASS >"$BUILD/kiosk.status"
echo "PocketOS kiosk profile: PASS"
