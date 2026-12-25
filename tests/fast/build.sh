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
python3 -B tools/check_ci_policy.py
python3 -B tests/test_ci_policy.py
python3 -B tools/check_contract_coverage.py --check
python3 -B tools/pvm_contract_examples.py --check
python3 -B tools/pvm_target_matrix.py --check
python3 -B tests/test_pvm_asm.py
python3 -B tests/test_wasm_build_identity.py
python3 -B tools/check_registry_schema.py --check
# Verify the editable design master and checked-in, freestanding path table.
python3 -B tools/extract_launcher_icons.py --check
python3 -B tests/test_extract_launcher_icons.py
python3 -B tools/generate_resource_design.py --check
python3 -B -m unittest discover -s tests -p "test_resource_design_*.py"
if [ "${POCKETOS_TEST_SVG_RENDER:-0}" = "1" ]; then
    python3 -B tests/test_app_designs.py --render
else
    python3 -B tests/test_app_designs.py
fi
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
# Catch fixed-state budget regressions on the no-video target early.
"$CXX" -std=c++17 -Isrc -Iacceptance/serial_only -fsyntax-only src/core/registry.cpp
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
build/fast/vm_contract_bridge
for seed in 0x451acc01 0x9e3779b9 0xa5a5a5a5; do
    build/fast/pvm_fuzz 0 "$seed"
done
build/fast/pvm_contract_examples
build/fast/time_display
build/fast/clock_outlines
build/fast/pocketgui_components
build/fast/pocketgui_riddim_workspace

build/fast/native_graphics

# Real Linux console smoke: cached target build, no SDL or external dependencies.
if [ "$(uname -s)" = Linux ]; then
    CXX="$CXX" JOBS="$JOBS" sh build.sh linux-console build
    python3 -B tests/linux_console.py build/linux_console/PocketOS --fast
fi
