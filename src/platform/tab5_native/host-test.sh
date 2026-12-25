#!/bin/sh
set -eu
cd "$(dirname "$0")"
CXX=${CXX:-c++}
ROOT=$(CDPATH= cd -- ../../.. && pwd)
BUILD=$(mktemp -d)
trap 'rm -rf "$BUILD"' EXIT HUP INT TERM
"$CXX" -std=c++17 -Wall -Wextra -Werror -pedantic -O2 -I"$ROOT/src" host-test.cpp -o "$BUILD/test"
"$BUILD/test"
"$CXX" -std=c++17 -Wall -Wextra -Werror -pedantic -g -O1 -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -fno-pie -no-pie -I"$ROOT/src" host-test.cpp -o "$BUILD/test-sanitized"
UBSAN_OPTIONS=${UBSAN_OPTIONS:-halt_on_error=1} ASAN_OPTIONS=${ASAN_OPTIONS:-detect_leaks=0:halt_on_error=1} "$BUILD/test-sanitized"
python3 test-release-tools.py
"$CXX" -std=c++17 -Wall -Wextra -Werror -pedantic -Wno-misleading-indentation -O2 -I"$ROOT/src" extended-test.cpp -o "$BUILD/extended"
"$BUILD/extended"
"$CXX" -std=c++17 -Wall -Wextra -Werror -pedantic -Wno-misleading-indentation -g -O1 -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -fno-pie -no-pie -I"$ROOT/src" extended-test.cpp -o "$BUILD/extended-san"
UBSAN_OPTIONS=${UBSAN_OPTIONS:-halt_on_error=1} ASAN_OPTIONS=${ASAN_OPTIONS:-detect_leaks=0:halt_on_error=1} "$BUILD/extended-san"
# Link the entire production core and native app catalogue using a mock provider.
. "$ROOT/src/sources.sh"
# shellcheck disable=SC2086
"$CXX" -std=c++17 -Wall -Wextra -Werror -pedantic -Wno-misleading-indentation -O1 -g -I"$ROOT/src" -I"$PWD" $POCKETOS_ALL_SOURCES $POCKETOS_APP_SOURCES app-integration-test.cpp -o "$BUILD/integration"
"$BUILD/integration"
# shellcheck disable=SC2086
"$CXX" -std=c++17 -Wall -Wextra -Werror -pedantic -Wno-misleading-indentation -O0 -g -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -fno-pie -no-pie -I"$ROOT/src" -I"$PWD" $POCKETOS_ALL_SOURCES $POCKETOS_APP_SOURCES app-integration-test.cpp -o "$BUILD/integration-san"
UBSAN_OPTIONS=${UBSAN_OPTIONS:-halt_on_error=1} ASAN_OPTIONS=${ASAN_OPTIONS:-detect_leaks=0:halt_on_error=1} "$BUILD/integration-san"
