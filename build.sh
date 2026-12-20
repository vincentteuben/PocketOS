#!/bin/sh
# PocketOS root build pipeline and target dispatcher.
# With no arguments, tests and benchmarks gate the desktop SDL simulator.

set -u
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)

if [ "$#" -eq 0 ]; then
    echo "PocketOS [1/3] build, test and cover a-shell_gtest"
    (cd "$ROOT/src/platform/a-shell_gtest" && sh ./build.sh) || exit $?
    echo
    echo "PocketOS [2/3] build and run performance target"
    (cd "$ROOT/src/platform/performance" && sh ./build.sh) || exit $?
    echo
    echo "PocketOS [3/3] build and run Desktop SDL (28-app catalogue)"
    cd "$ROOT/src/platform/linux_sdl" || exit 2
    exec sh ./build.sh
fi

TARGET="$1"
shift

if [ "$TARGET" = "release-host" ]; then
    python3 "$ROOT/tools/check_public_api.py" || exit $?
    echo "PocketOS host release [Tab5] native platform logic and sanitizers"
    (cd "$ROOT/src/platform/tab5_native" && sh ./build.sh test) || exit $?
    echo "PocketOS host release [1/9] unit tests and coverage"
    (cd "$ROOT/src/platform/a-shell_gtest" && sh ./build.sh) || exit $?
    echo "PocketOS host release [2/9] acceptance and validation.ppm"
    (cd "$ROOT/acceptance" && sh ./build.sh) || exit $?
    echo "PocketOS host release [3/9] performance"
    (cd "$ROOT/src/platform/performance" && sh ./build.sh) || exit $?
    echo "PocketOS host release [4/9] deterministic PPM target"
    (cd "$ROOT/src/platform/ppm_800x480" && sh ./build.sh) || exit $?
    echo "PocketOS host release [5/9] freestanding target"
    (cd "$ROOT/src/platform/freestanding" && sh ./build.sh) || exit $?
    echo "PocketOS host release [6/9] kiosk target"
    (cd "$ROOT/src/platform/kiosk" && sh ./build.sh) || exit $?
    echo "PocketOS host release [7/9] SDK examples"
    sh "$ROOT/tools/check_examples.sh" || exit $?
    echo "PocketOS host release [8/9] Desktop SDL build"
    (cd "$ROOT/src/platform/linux_sdl" && sh ./build.sh --no-run) || exit $?
    echo "PocketOS host release [9/9] sanitizers and reports"
    (cd "$ROOT/src/platform/a-shell_gtest" && sh ./build.sh --sanitize) || exit $?
    (cd "$ROOT/acceptance" && sh ./build.sh --sanitize) || exit $?
    exec python3 "$ROOT/tools/generate_release_docs.py"
fi

if [ "$TARGET" = "embedded-release" ]; then
    echo "PocketOS embedded release [1/2] Waveshare compile"
    (cd "$ROOT/src/platform/waveshare_esp32s3_1_8_superamoled" && sh ./build.sh) || exit $?
    echo "PocketOS embedded release [2/2] physical hardware evidence"
    python3 "$ROOT/tools/verify_waveshare_evidence.py" || exit $?
    exec python3 "$ROOT/tools/generate_release_docs.py" --final
fi

if [ "$TARGET" = "release" ]; then
    sh "$ROOT/build.sh" release-host || exit $?
    sh "$ROOT/build.sh" embedded-release || exit $?
    exec sh "$ROOT/tools/make_release.sh"
fi

case "$TARGET" in
    tab5|tab5_native)
        TARGET_DIR="src/platform/tab5_native" ;;
    linux_sdl|linux|windows_sdl|windows|macos_sdl|macos|osx|sdl|sdl32|desktop)
        TARGET_DIR="src/platform/linux_sdl" ;;
    a-shell_gtest|ashell|test)
        TARGET_DIR="src/platform/a-shell_gtest" ;;
    null)
        TARGET_DIR="src/platform/null" ;;
    ppm|ppm_800x480|screenshot)
        TARGET_DIR="src/platform/ppm_800x480" ;;
    freestanding|bare)
        TARGET_DIR="src/platform/freestanding" ;;
    kiosk)
        TARGET_DIR="src/platform/kiosk" ;;
    performance|perf|benchmark)
        TARGET_DIR="src/platform/performance" ;;
    acceptance|accept)
        TARGET_DIR="acceptance" ;;
    sanitizer|sanitizers|asan|ubsan)
        echo "PocketOS sanitizers [1/2] unit suite"
        (cd "$ROOT/src/platform/a-shell_gtest" && sh ./build.sh --sanitize) || exit $?
        echo "PocketOS sanitizers [2/2] acceptance suite"
        cd "$ROOT/acceptance" || exit 2
        exec sh ./build.sh --sanitize ;;
    waveshare|waveshare_1_8|waveshare_esp32s3_1_8_superamoled)
        TARGET_DIR="src/platform/waveshare_esp32s3_1_8_superamoled" ;;
    *)
        echo "PocketOS: unknown target '$TARGET'"
        echo "Available: tab5, desktop, test, performance, null, ppm_800x480, freestanding, kiosk, waveshare, acceptance, sanitizer, release-host, embedded-release, release"
        exit 2 ;;
esac

[ -d "$ROOT/$TARGET_DIR" ] || { echo "PocketOS: missing $TARGET_DIR"; exit 2; }
echo "PocketOS root -> $TARGET_DIR"
cd "$ROOT/$TARGET_DIR" || exit 2
exec sh ./build.sh "$@"
