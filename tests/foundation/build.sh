#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
cd "$ROOT"
ROOT=.
. ./src/sources.sh
CXX=${CXX:-clang++}
MODE=${1:-normal}
FLAGS=
case "$MODE" in
  normal) ;;
  sanitize) FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer" ;;
  *) echo "usage: $0 [normal|sanitize]" >&2; exit 2 ;;
esac
mkdir -p "build/foundation/$MODE"
"$CXX" -std=c++17 -O0 -g -Wall -Wextra -Werror -pedantic $FLAGS \
    -Isrc -Isrc/platform/linux_sdl $POCKETOS_ALL_SOURCES $POCKETOS_APP_SOURCES \
    src/platform/linux_sdl/platform_sdl.cpp tests/foundation/unit.cpp \
    -ldl -o "build/foundation/$MODE/unit"
"build/foundation/$MODE/unit"
"$CXX" -std=c++17 -O2 -g -Wall -Wextra -Werror -pedantic $FLAGS \
    -Isrc tests/time_display.cpp -o "build/foundation/$MODE/time_display"
"build/foundation/$MODE/time_display"
CXX="$CXX" sh tests/pocketgui.sh "$MODE"

