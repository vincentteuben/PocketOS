#!/bin/sh
# A-Shell/WASI PocketOS target.
# This is the default repository build target and owns the full test pipeline.

set -u

TARGET_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ROOT=$(CDPATH= cd -- "$TARGET_DIR/../../.." && pwd)
CXX="${CXX:-clang++}"
BUILD="$TARGET_DIR/build"
SANITIZE=0
SANITIZER_FLAGS=""
if [ "${1:-}" = "--sanitize" ]; then
    SANITIZE=1
    SANITIZER_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer"
    BUILD="$TARGET_DIR/build-sanitize"
    ASAN_OPTIONS="detect_leaks=0:halt_on_error=1"
    UBSAN_OPTIONS="halt_on_error=1:print_stacktrace=1"
    export ASAN_OPTIONS UBSAN_OPTIONS
    shift
fi
[ "$#" -eq 0 ] || { echo "ERROR: unknown arguments: $*"; exit 2; }
COMMON="-std=c++17 -Wall -Wextra -Werror -Wno-unused-command-line-argument -pedantic -O0 -g $SANITIZER_FLAGS -I$ROOT/src -I$ROOT/tests -I$TARGET_DIR"
COV="-fprofile-instr-generate -fcoverage-mapping"
BUILD_ID="2026-08-20-TARGETS-ASHELL-V2"

fail(){ echo; echo "ERROR [$1]: $2"; exit 1; }
command -v "$CXX" >/dev/null 2>&1 || fail preflight "$CXX not found"

echo "PocketOS target: a-shell_gtest"
echo "Build ID: $BUILD_ID"
echo "Compiler: $CXX"
TARGET_TRIPLE=$($CXX -dumpmachine 2>/dev/null || echo unknown)
echo "Compiler target: $TARGET_TRIPLE"
echo "Settings: $TARGET_DIR/pocket_os_settings.h"
echo

RELOC_EXTRA=""
case "$TARGET_TRIPLE" in *linux*|*darwin*) RELOC_EXTRA="-no-pie";; esac

. "$ROOT/src/sources.sh"
CORE_SOURCES="$POCKETOS_ALL_SOURCES"
APP_SRC="$ROOT/src/apps/pocket_os_apps.cpp"
PLATFORM_SRC="$TARGET_DIR/pocket_os_platform_gtest.cpp"
NULL_SRC="$ROOT/src/platform/null/pocket_os_platform_null.cpp"

rm -rf "$BUILD" || fail clean "cannot remove build directory"
mkdir -p "$BUILD/obj/core" "$BUILD/obj/apps" "$BUILD/obj/platform" || fail mkdir "cannot create build directory"

echo "[1/6] compile libraries"
CORE_OBJECTS=""; index=0
for src in $CORE_SOURCES; do
    index=$((index+1)); obj="$BUILD/obj/core/core_$index.o"
    echo "  core[$index] $(basename "$src")"
    # shellcheck disable=SC2086
    $CXX $COMMON -c "$src" -o "$obj" || fail compile "$src"
    CORE_OBJECTS="$CORE_OBJECTS $obj"
done
# shellcheck disable=SC2086
$CXX $COMMON -c "$APP_SRC" -o "$BUILD/obj/apps/apps.o" || fail compile "$APP_SRC"
# shellcheck disable=SC2086
$CXX $COMMON -DPOCKET_OS_PLATFORM_GTEST -c "$PLATFORM_SRC" -o "$BUILD/obj/platform/platform.o" || fail compile "$PLATFORM_SRC"

# Pure relocatable libraries: no CRT and therefore no accidental _start.
# shellcheck disable=SC2086
$CXX -nostdlib $RELOC_EXTRA -Wl,-r $CORE_OBJECTS -o "$BUILD/pocket_os.o" || fail library pocket_os.o
cp "$BUILD/obj/apps/apps.o" "$BUILD/pocket_os_apps.o" || fail library pocket_os_apps.o
cp "$BUILD/obj/platform/platform.o" "$BUILD/pocket_os_platform.o" || fail library pocket_os_platform.o

echo "[2/6] unit tests"
# shellcheck disable=SC2086
$CXX $COMMON -DPOCKET_OS_PLATFORM_GTEST -DPOCKET_OS_SOURCE_ROOT=\"$ROOT\" \
    "$ROOT/tests/pocket_os_all_test.cpp" \
    "$BUILD/pocket_os.o" "$BUILD/pocket_os_apps.o" "$BUILD/pocket_os_platform.o" \
    -o "$BUILD/pocket_os_tests" || fail link-tests tests
if "$BUILD/pocket_os_tests" >"$BUILD/test-results.txt" 2>&1; then
    cat "$BUILD/test-results.txt"
else
    cat "$BUILD/test-results.txt"
    fail tests "unit tests failed"
fi

echo "[3/6] NULL target cross-check"
# Compile the NULL backend using NULL's own settings, not this target's.
NULL_SETTINGS="$ROOT/src/platform/null"
NULL_COMMON="-std=c++17 -Wall -Wextra -Werror -Wno-unused-command-line-argument -pedantic -O0 -g $SANITIZER_FLAGS -I$ROOT/src -I$ROOT/tests -I$NULL_SETTINGS"
NULL_CORE_OBJECTS=""; index=0
mkdir -p "$BUILD/obj/nullcore"
for src in $CORE_SOURCES; do
    index=$((index+1)); obj="$BUILD/obj/nullcore/core_$index.o"
    # shellcheck disable=SC2086
    $CXX $NULL_COMMON -c "$src" -o "$obj" || fail null-compile "$src"
    NULL_CORE_OBJECTS="$NULL_CORE_OBJECTS $obj"
done
# shellcheck disable=SC2086
$CXX $NULL_COMMON -c "$APP_SRC" -o "$BUILD/obj/apps/null_apps.o" || fail null-compile "$APP_SRC"
# shellcheck disable=SC2086
$CXX $NULL_COMMON -c "$NULL_SRC" -o "$BUILD/obj/platform/null.o" || fail null-compile "$NULL_SRC"
# shellcheck disable=SC2086
$CXX -nostdlib $RELOC_EXTRA -Wl,-r $NULL_CORE_OBJECTS -o "$BUILD/null_pocket_os.o" || fail null-library pocket_os.o
# shellcheck disable=SC2086
$CXX $NULL_COMMON "$ROOT/tests/pocket_os_null_test.cpp" "$BUILD/null_pocket_os.o" "$BUILD/obj/apps/null_apps.o" "$BUILD/obj/platform/null.o" -o "$BUILD/null_smoke" || fail null-link smoke
"$BUILD/null_smoke" || fail null-smoke run
echo "NULL target: PASS"

echo "[4/6] target settings matrix"
for SETTINGS in "$ROOT"/src/platform/*/pocket_os_settings.h; do
    SETTINGS_DIR=$(dirname "$SETTINGS")
    SETTINGS_NAME=$(basename "$SETTINGS_DIR")
    printf '  %-42s' "$SETTINGS_NAME"
    $CXX -std=c++17 -Wall -Wextra -Werror -pedantic -fsyntax-only \
        -I"$ROOT/src" -I"$SETTINGS_DIR" \
        "$ROOT/tests/pocket_os_settings_contract.cpp" \
        || fail settings "$SETTINGS_NAME"
    echo "PASS"
done

INVALID_SETTINGS="$ROOT/tests/settings/invalid_air"
if $CXX -std=c++17 -fsyntax-only -I"$ROOT/src" -I"$INVALID_SETTINGS" \
    "$ROOT/tests/pocket_os_settings_contract.cpp" >/dev/null 2>&1; then
    fail settings "invalid AIR configuration was accepted"
fi
echo "  invalid_air dependency rejection          PASS"

echo "[5/6] coverage"
if [ "$SANITIZE" -eq 1 ]; then
    echo "AddressSanitizer + UndefinedBehaviorSanitizer: PASS"
    printf '%s\n' "PASS" >"$BUILD/sanitizers.status"
else
PROFDATA=$(command -v llvm-profdata 2>/dev/null || true)
LLVMCOV=$(command -v llvm-cov 2>/dev/null || true)
if [ -n "$PROFDATA" ] && [ -n "$LLVMCOV" ]; then
    # shellcheck disable=SC2086
    $CXX $COMMON -DPOCKET_OS_PLATFORM_GTEST -DPOCKET_OS_SOURCE_ROOT=\"$ROOT\" \
        $COV "$ROOT/tests/pocket_os_all_test.cpp" $CORE_SOURCES "$APP_SRC" \
        "$PLATFORM_SRC" -o "$BUILD/coverage" || fail coverage-compile suite
    LLVM_PROFILE_FILE="$BUILD/pocket_os.profraw" "$BUILD/coverage" >/dev/null || fail coverage-run suite
    "$PROFDATA" merge -sparse "$BUILD/pocket_os.profraw" -o "$BUILD/pocket_os.profdata" || fail coverage profdata
    "$LLVMCOV" report "$BUILD/coverage" -instr-profile="$BUILD/pocket_os.profdata" \
        "$ROOT/src/core/pocket_os.cpp" \
        "$ROOT/src/core/animation.cpp" \
        "$ROOT/src/core/boot.cpp" \
        "$ROOT/src/core/graphics.cpp" \
        "$ROOT/src/core/performance.cpp" \
        "$ROOT/src/core/gui.cpp" \
        "$ROOT/src/core/gui_objects.cpp" \
        "$ROOT/src/core/registry.cpp" \
        "$ROOT/src/core/shell.cpp" >"$BUILD/coverage.txt" \
        || fail coverage-report llvm
    cat "$BUILD/coverage.txt"
    python3 "$ROOT/tools/check_coverage.py" llvm "$BUILD/coverage.txt" \
        || fail coverage-threshold llvm
else
    GCOV_CXX=$(command -v g++ 2>/dev/null || true)
    GCOV_TOOL=$(command -v gcov 2>/dev/null || true)
    if [ -n "$GCOV_CXX" ] && [ -n "$GCOV_TOOL" ]; then
        GCOV_BUILD="$BUILD/gcov"
        # GCC diagnoses legacy compact statements as misleading indentation;
        # Clang remains the warning-as-error compiler for the mandatory build.
        GCOV_COMMON="-std=c++17 -Wall -Wextra -Wno-misleading-indentation -pedantic -O0 -g --coverage -I$ROOT/src -I$ROOT/tests -I$TARGET_DIR"
        mkdir -p "$GCOV_BUILD/obj" "$GCOV_BUILD/report" \
            || fail coverage-mkdir "$GCOV_BUILD"
        GCOV_OBJECTS=""
        index=0
        for src in $CORE_SOURCES; do
            index=$((index+1)); obj="$GCOV_BUILD/obj/core_$index.o"
            # shellcheck disable=SC2086
            $GCOV_CXX $GCOV_COMMON -c "$src" -o "$obj" \
                || fail coverage-compile "$src"
            GCOV_OBJECTS="$GCOV_OBJECTS $obj"
        done
        # shellcheck disable=SC2086
        $GCOV_CXX $GCOV_COMMON -c "$APP_SRC" -o "$GCOV_BUILD/obj/apps.o" \
            || fail coverage-compile "$APP_SRC"
        # shellcheck disable=SC2086
        $GCOV_CXX $GCOV_COMMON -DPOCKET_OS_PLATFORM_GTEST -c "$PLATFORM_SRC" \
            -o "$GCOV_BUILD/obj/platform.o" \
            || fail coverage-compile "$PLATFORM_SRC"
        # shellcheck disable=SC2086
        $GCOV_CXX $GCOV_COMMON -DPOCKET_OS_PLATFORM_GTEST \
            -DPOCKET_OS_SOURCE_ROOT=\"$ROOT\" \
            -c "$ROOT/tests/pocket_os_all_test.cpp" \
            -o "$GCOV_BUILD/obj/tests.o" \
            || fail coverage-compile tests
        # shellcheck disable=SC2086
        $GCOV_CXX --coverage $GCOV_OBJECTS "$GCOV_BUILD/obj/apps.o" \
            "$GCOV_BUILD/obj/platform.o" "$GCOV_BUILD/obj/tests.o" \
            -o "$GCOV_BUILD/coverage" || fail coverage-link suite
        "$GCOV_BUILD/coverage" >/dev/null || fail coverage-run suite
        echo "Coverage engine: gcov"
        (
            cd "$GCOV_BUILD/report" || exit 1
            for index in 1 2 3 4 5 6 7 8 9 10 11 12 13 14; do
                "$GCOV_TOOL" -b -c "../obj/core_$index.gcno" || exit 1
            done
        ) || fail coverage-report gcov
        python3 "$ROOT/tools/check_coverage.py" gcov "$GCOV_BUILD/report" \
            || fail coverage-threshold gcov
    else
        echo "Coverage: unavailable (install LLVM coverage tools or GCC/gcov)"
    fi
fi
fi

echo "[6/6] done"
echo "PocketOS target a-shell_gtest: PASS"
echo "Libraries:"
echo "  $BUILD/pocket_os.o"
echo "  $BUILD/pocket_os_platform.o"
echo "  $BUILD/pocket_os_apps.o"
