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
# The fast target intentionally excludes the actual SDL adapter.
"$CXX" -std=c++17 -O0 -g -Wall -Wextra -Werror -pedantic $FLAGS \
    -Isrc -Isrc/platform/linux_sdl src/platform/linux_sdl/platform_sdl.cpp \
    tests/foundation/legacy_adapter.cpp -ldl -o "build/foundation/$MODE/legacy_adapter"
ADAPTER_EXE="$PWD/build/foundation/$MODE/legacy_adapter"
ADAPTER_DIR=$(mktemp -d)
trap 'rm -rf "$ADAPTER_DIR"' EXIT HUP INT TERM
(cd "$ADAPTER_DIR" && "$ADAPTER_EXE")
CXX="$CXX" sh tests/pocketgui.sh "$MODE"

# The optional memory API must also work in a heap-disabled build. Link the
# actual core/context with unused sections discarded on the Linux CI host.
"$CXX" -std=c++17 -O0 -g -Wall -Wextra -Werror -pedantic $FLAGS \
    -DPOCKETOS_EXTENDED_APP_MEMORY=0 -ffunction-sections -fdata-sections \
    -Isrc -Isrc/platform/linux_sdl src/core/pocket_os.cpp src/core/context.cpp \
    tests/foundation/extended_memory_disabled.cpp -Wl,--gc-sections \
    -o "build/foundation/$MODE/extended_memory_disabled"
"build/foundation/$MODE/extended_memory_disabled"
