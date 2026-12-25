#!/bin/sh
set -eu
cd "$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)"
ROOT=.
. ./src/sources.sh
CXX=${CXX:-clang++}
MODE=${1:-normal}
FLAGS=
case "$MODE" in
 normal) ;;
 sanitize) FLAGS="-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer"; export UBSAN_OPTIONS=halt_on_error=1 ;;
 *) exit 2 ;;
esac
BUILD="build/standalone/$MODE"
mkdir -p "$BUILD"
"$CXX" -std=c++17 -Wall -Wextra -Werror -pedantic $FLAGS -Isrc tests/alarm_model.cpp -o "$BUILD/alarm_model"
"$BUILD/alarm_model"
for dir in $(find src/platform acceptance/serial_only tests/standalone/null tests/standalone/kiosk -name pocket_os_settings.h -exec dirname {} \; | sort); do
    "$CXX" -std=c++17 -Wall -Wextra -Werror -pedantic -Isrc -I"$dir" -fsyntax-only tests/standalone/settings_contract.cpp
    echo "Settings $dir: PASS"
done
if "$CXX" -std=c++17 -Isrc -Itests/standalone/invalid_air -fsyntax-only tests/standalone/settings_contract.cpp >"$BUILD/invalid-air.log" 2>&1; then
    echo "Invalid AIR configuration unexpectedly compiled" >&2
    exit 1
fi
grep -F 'POCKET_OS_APP_AIR requires POCKET_OS_SERVICE_NETWORK' "$BUILD/invalid-air.log"
for profile in null kiosk; do
    "$CXX" -std=c++17 -O0 -g -Wall -Wextra -Werror -pedantic $FLAGS \
        -Isrc -I"tests/standalone/$profile" $POCKETOS_CORE_SOURCES \
        $POCKETOS_RESOURCE_SOURCES $POCKETOS_RUNTIME_SOURCES \
        src/drivers/video.cpp src/drivers/serial.cpp src/drivers/register.cpp \
        src/services/video.cpp src/services/theme.cpp src/services/register.cpp \
        $POCKETOS_APP_SOURCES tests/standalone/null_platform.cpp \
        "tests/standalone/${profile}_test.cpp" -o "$BUILD/$profile"
    "$BUILD/$profile"
    echo "$profile: PASS"
done
