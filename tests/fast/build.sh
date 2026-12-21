#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
cd "$ROOT"
case "${1:-}" in
    '') ;;
    clean) rm -rf build/fast ;;
    *) echo "usage: $0 [clean]" >&2; exit 2 ;;
esac
ROOT=.
. ./src/sources.sh
sh tests/fast/check_contracts.sh
# Guard the app composition boundary: new built-ins must register as a
# separate source, not reintroduce a unity build or become unlinked.
for app_source in src/apps/*/*.cpp; do
    case " $POCKETOS_APP_SOURCES " in
        *" ./$app_source "*) ;;
        *) printf 'FAST: missing app source %s in src/sources.sh\n' "$app_source" >&2; exit 1 ;;
    esac
done
if grep -nE '^[[:space:]]*#[[:space:]]*include[[:space:]]+["<][^">]*\.cpp[">]' src/apps/pocket_os_apps.cpp src/apps/*/*.cpp; then
    echo 'FAST: do not include application implementation .cpp files' >&2
    exit 1
fi
CXX=${CXX:-c++}
JOBS=${JOBS:-$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 2)}
# Cap default parallelism on unusually large or memory-constrained CI hosts.
if [ "$JOBS" -gt 12 ]; then JOBS=12; fi
mkdir -p build/fast
# Invalidate objects and relink when compiler, manifest or build rules change.
{
    printf '%s\n' "$CXX" "$(command -v "$CXX")" "$("$CXX" --version)" "$POCKETOS_ALL_SOURCES $POCKETOS_APP_SOURCES"
    cat tests/fast/Makefile tests/fast/build.sh src/sources.sh
} > build/fast/configuration.new
if ! cmp -s build/fast/configuration.new build/fast/configuration; then
    mv build/fast/configuration.new build/fast/configuration
else
    rm build/fast/configuration.new
fi
make -j"$JOBS" -f tests/fast/Makefile CXX="$CXX" \
    SOURCES="$POCKETOS_ALL_SOURCES $POCKETOS_APP_SOURCES tests/foundation/unit.cpp"
build/fast/unit
build/fast/time_display
build/fast/clock_outlines
build/fast/pocketgui_components
build/fast/pocketgui_riddim_workspace
build/fast/wasm_heap
build/fast/extended_memory_disabled
