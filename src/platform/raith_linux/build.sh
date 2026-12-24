#!/bin/sh
set -eu
TARGET=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ROOT=$(CDPATH= cd -- "$TARGET/../../.." && pwd)
cd "$ROOT"
MODE=run
case "${1:-}" in
    run|build|test|sanitize) MODE=$1; shift ;;
esac
if [ "$#" -gt 0 ]; then
    if [ "$MODE" != run ] || [ "$#" -ne 1 ] || [ "$1" != --fullscreen ]; then
        echo "Use [run|build|test|sanitize] [--fullscreen (run only)]" >&2
        exit 1
    fi
fi
case "$MODE" in run|build|test|sanitize) ;; *) echo "Use run, build, test or sanitize" >&2; exit 1;; esac
[ "$(uname -s):$(uname -m)" = Linux:x86_64 ] || { echo "RAITH Linux requires Linux x86_64"; exit 1; }
pkg-config --atleast-version=3.2.2 sdl3 || { echo "SDL3 >= 3.2.2 development libraries required (audio gain fix)"; exit 1; }
WIDTH=${RAITH_HOST_WIDTH:-1280}
HEIGHT=${RAITH_HOST_HEIGHT:-720}
case "$WIDTH:$HEIGHT" in
    1280:720) OUT="$TARGET/build" ;;
    1920:1080) OUT="$TARGET/build/xl" ;;
    *) echo "Unsupported desktop profile" >&2; exit 1 ;;
esac
mkdir -p "$OUT"
BOOT_LOGO_FLAGS=
if python3 "$ROOT/tools/generate_native_boot.py" "$ROOT/design/PocketOS_banner.svg" "$OUT/pocketos_boot_native.h" "$((WIDTH*4/5))"; then
    BOOT_LOGO_FLAGS=-DPOCKETOS_NATIVE_BOOT_SVG
else
    echo "WARNING: native SVG boot logo unavailable; using built-in fallback" >&2
    if [ "${POCKETOS_REQUIRE_NATIVE_BOOT:-0}" = 1 ]; then exit 1; fi
fi
get() {
    if [ ! -d "$OUT/$1" ]; then
        git clone --no-checkout "https://github.com/vincentteuben/$2.git" "$OUT/$1"
        git -C "$OUT/$1" checkout --detach "$3"
    fi
    [ "$(git -C "$OUT/$1" rev-parse HEAD)" = "$3" ] && [ -z "$(git -C "$OUT/$1" status --porcelain --untracked-files=all)" ]
}
get raith-b5c408d raith b5c408de7d139be074959c9cd9318d62bda7df6c
get contracts-4fc27a9 PocketOS-Contracts 4fc27a97f209f231f355785defb20fee5df6c1d3
get atum atum 235cc76ee0e51faa3487a875a4f2c26d9e31c93a
get demo Demo 459c9fabc9bf0221f3f61367e2a2a23c059c7b6b
ROOT=.
. ./src/sources.sh
FLAGS=-O2
if [ "$MODE" = test ]; then FLAGS="-O2 -g"; fi
BIN=PocketOS-RAITH
LOADER_FLAGS=
LINK_FLAGS=
if [ "$MODE" = sanitize ]; then
    FLAGS="-O2 -g -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer"
    BIN=PocketOS-RAITH-SAN
    if [ "${POCKETOS_SHARED_ASAN:-0}" = 1 ]; then LINK_FLAGS=-shared-libasan; fi
    # The validated raw BOOT entry has no Clang function-type metadata.
    # Keep ASan and all other UBSan checks on the loader, and every check on the OS.
    LOADER_FLAGS=-fno-sanitize=function
    export ASAN_OPTIONS=detect_leaks=1:halt_on_error=1
    export UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1
fi
# Build the pinned original desktop Demo as its own library so RASTA's
# concrete Display type stays distinct from the PocketOS hardware contract.
DEMO_BUILD="$OUT/demo-build-$BIN"
cmake -S "$OUT/demo" -B "$DEMO_BUILD" -DDEMO_HEADLESS=ON \
    -DBUILD_SHARED_LIBS=OFF -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_CXX_COMPILER="${CXX:-clang++}" -DCMAKE_CXX_FLAGS="$FLAGS"
cmake --build "$DEMO_BUILD" --target logo --parallel 2
"${CXX:-clang++}" -std=c++17 $FLAGS $LOADER_FLAGS -Wall -Wextra -Werror -pedantic -DATUM_BURNER_NULL \
    -I"$OUT/atum/include" -c "$OUT/atum/src/target/posix/bootloader.cpp" -o "$OUT/$BIN-bootloader.o"
"${CXX:-clang++}" -std=c++17 $FLAGS -Wall -Wextra -Werror -pedantic -DATUM_BURNER_NULL -DPOCKETOS_RAITH_LINUX $BOOT_LOGO_FLAGS -DRAITH_HOST_WIDTH="$WIDTH" -DRAITH_HOST_HEIGHT="$HEIGHT" \
    -Isrc -I"$TARGET" -I"$OUT" -I"$OUT/raith-b5c408d/include" -I"$OUT/contracts-4fc27a9" -I"$OUT/atum/include" $(pkg-config --cflags sdl3) \
    $POCKETOS_ALL_SOURCES $POCKETOS_APP_SOURCES "$TARGET/../raith_null/main.cpp" \
    "$OUT/$BIN-bootloader.o" "$DEMO_BUILD/liblogo.a" "$DEMO_BUILD/_deps/tinyxml2-build/libtinyxml2.a" $LINK_FLAGS $(pkg-config --libs sdl3) -lz -o "$OUT/$BIN"
cd "$OUT"
if [ "$MODE" = build ]; then exit 0; fi
if [ "$MODE" = test ] || [ "$MODE" = sanitize ]; then
    RUN=$(mktemp -d)
    trap 'rm -rf "$RUN"' EXIT HUP INT TERM
    cd "$RUN"
    "${CXX:-clang++}" -std=c++17 $FLAGS -Wall -Wextra -Werror -pedantic \
        -I"$TARGET/../../" "$TARGET/../../../tests/clock_outlines.cpp" $LINK_FLAGS -o "$RUN/clock-outlines"
    "$RUN/clock-outlines"
    python3 "$TARGET/../../../tests/test_host_screenshot.py"
    python3 "$TARGET/../../../tests/hosted_resource_import.py" "$OUT/$BIN"
    "$OUT/$BIN" --install
    sha256sum raith-boot.bin > boot.sha256
    for mode in --smoke --smoke-restart; do
        RAITH_TRACE_TEARDOWN=1 SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy timeout 180 "$OUT/$BIN" "$mode" </dev/null
        sha256sum -c boot.sha256
        test -s pocketos-files.rfs
        python3 "$TARGET/../../../tests/verify_host_screenshot.py" . --width "$WIDTH" --height "$HEIGHT"
        if [ "$mode" = --smoke-restart ]; then
            cp screenshots/screenshot-000001.png screenshot.png
        fi
        rm -r screenshots
    done
    cp raith-boot.bin trusted.bin
    printf '\377' | dd of=raith-boot.bin bs=1 seek=12 count=1 conv=notrunc status=none
    status=0
    "$OUT/$BIN" --smoke </dev/null || status=$?
    if [ "$status" -ne 5 ]; then
        echo "FAIL: corrupt boot image expected exit 5, got $status" >&2
        exit 1
    fi
    echo "ATUM corrupt image: explicit rejection PASS"
    mv trusted.bin raith-boot.bin
    sha256sum -c boot.sha256
    # Keep the same verified restart frames as the Windows acceptance.
    cp launcher.ppm fountain.ppm hello.ppm spectacle.ppm \
       riddim-pattern.ppm riddim-mixer.ppm resource-preview.ppm \
       alarm.ppm alarm-clock.ppm alarm-stopwatch.ppm alarm-timer.ppm \
       screenshot-reference.ppm screenshot.png "$OUT/"
    exit 0
fi
if [ ! -e raith-boot.bin ]; then ./PocketOS-RAITH --install; fi
exec ./PocketOS-RAITH "$@"
