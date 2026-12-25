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
  sanitize) FLAGS="-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer" ;;
  *) echo "usage: $0 [normal|sanitize]" >&2; exit 2 ;;
esac
mkdir -p "build/foundation/$MODE"
"$CXX" -std=c++17 -O0 -g -Wall -Wextra -Werror -pedantic -DPOCKETOS_CONTRACT_BACKENDS=1 -DPOCKETOS_GRAPHICS_RETAINED_REGIONS=1 $FLAGS \
    -Isrc -Isrc/platform/linux_sdl $POCKETOS_ALL_SOURCES $POCKETOS_APP_SOURCES \
    src/platform/linux_sdl/platform_sdl.cpp tests/foundation/unit.cpp \
    -ldl -o "build/foundation/$MODE/unit"
"build/foundation/$MODE/unit"
"$CXX" -std=c++17 -O1 -g -Wall -Wextra -Werror -pedantic $FLAGS -Isrc \
    src/vm/vm.cpp tests/vm_contract_bridge.cpp -o "build/foundation/$MODE/vm_contract_bridge"
"build/foundation/$MODE/vm_contract_bridge"
# Include the generated 87-operation contract examples in both modes.
"$CXX" -std=c++17 -O1 -g -Wall -Wextra -Werror -pedantic $FLAGS -Isrc \
    src/vm/vm.cpp tests/pvm_contract_examples.cpp -o "build/foundation/$MODE/pvm_contract_examples"
"build/foundation/$MODE/pvm_contract_examples"
# Three reproducible seed streams; one minute total under sanitizers in CI.
"$CXX" -std=c++17 -O1 -g -Wall -Wextra -Werror -pedantic $FLAGS -Isrc \
    src/vm/vm.cpp tests/pvm_fuzz.cpp -o "build/foundation/$MODE/pvm_fuzz"
SECONDS_PER_SEED=0
if [ "$MODE" = sanitize ]; then SECONDS_PER_SEED=20; fi
for seed in 0x451acc01 0x9e3779b9 0xa5a5a5a5; do
    UBSAN_OPTIONS=halt_on_error=1 "build/foundation/$MODE/pvm_fuzz" "$SECONDS_PER_SEED" "$seed"
done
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

