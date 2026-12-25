#!/bin/sh
set -eu
cd "$(CDPATH= cd -- "$(dirname -- "$0")/../../.." && pwd)"
ROOT=.
MODE=${1:-run}
case "$MODE" in
    build|run|test|sanitize) ;;
    *) echo "Use linux-console [build|run|test|sanitize]" >&2; exit 2 ;;
esac
[ "$(uname -s)" = Linux ] || { echo "linux_console requires Linux" >&2; exit 1; }
. ./src/sources.sh
CXX=${CXX:-c++}
JOBS=${JOBS:-$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 2)}
[ "$JOBS" -le 12 ] || JOBS=12
OUT=build/linux_console
FLAGS="-O2"
if [ "$MODE" = sanitize ]; then
    OUT=build/linux_console/sanitize
    FLAGS="-O2 -g -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer"
    export UBSAN_OPTIONS=halt_on_error=1
fi
mkdir -p "$OUT"
SOURCES="$POCKETOS_ALL_SOURCES ./src/platform/linux_console/main.cpp"
{
    printf '%s\n' "$CXX" "$(command -v "$CXX")" "$("$CXX" --version)" "$FLAGS" "$SOURCES"
    cat src/platform/linux_console/build.sh src/platform/linux_console/Makefile src/sources.sh
} > "$OUT/configuration.new"
if ! cmp -s "$OUT/configuration.new" "$OUT/configuration"; then
    mv "$OUT/configuration.new" "$OUT/configuration"
else
    rm "$OUT/configuration.new"
fi
make -j"$JOBS" -f src/platform/linux_console/Makefile CXX="$CXX" OUT="$OUT" OPT="$FLAGS" SOURCES="$SOURCES"
case "$MODE" in
    run) exec "$OUT/PocketOS" ;;
    test|sanitize) python3 tests/linux_console.py "$OUT/PocketOS" ;;
esac
