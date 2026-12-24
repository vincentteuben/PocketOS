#!/bin/sh
set -eu
TARGET=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ROOT=$(CDPATH= cd -- "$TARGET/../../.." && pwd)
cd "$ROOT"
[ "$(uname -s):$(uname -m)" = Linux:x86_64 ] || { echo "RAITH NULL requires Linux x86_64"; exit 1; }
OUT="$TARGET/build"
mkdir -p "$OUT"
get() {
    if [ ! -d "$OUT/$1" ]; then git clone --no-checkout "https://github.com/vincentteuben/$2.git" "$OUT/$1"; git -C "$OUT/$1" checkout --detach "$3"; fi
    [ "$(git -C "$OUT/$1" rev-parse HEAD)" = "$3" ] && [ -z "$(git -C "$OUT/$1" status --porcelain --untracked-files=all)" ]
}
get raith-ecade94 raith ecade94f47cfa7d60a996b05a2577bf8e372f041
get contracts-4fc27a9 PocketOS-Contracts 4fc27a97f209f231f355785defb20fee5df6c1d3
get atum atum 235cc76ee0e51faa3487a875a4f2c26d9e31c93a
cmp src/pocketos/contracts/File.h "$OUT/contracts-4fc27a9/File.h"
cmp src/pocketos/contracts/Resource.h "$OUT/contracts-4fc27a9/Resource.h"
cmp src/pocketos/contracts/ResourceManager.h "$OUT/contracts-4fc27a9/ResourceManager.h"
ROOT=.
. ./src/sources.sh
"${CXX:-clang++}" -std=c++17 -O2 -Wall -Wextra -Werror -pedantic -DATUM_BURNER_NULL -DPOCKETOS_RAITH_NULL \
    -Isrc -I"$TARGET" -I"$OUT/raith-ecade94/include" -I"$OUT/contracts-4fc27a9" -I"$OUT/atum/include" \
    $POCKETOS_ALL_SOURCES $POCKETOS_APP_SOURCES "$TARGET/main.cpp" \
    "$OUT/atum/src/target/posix/bootloader.cpp" -o "$OUT/PocketOS-RAITH-NULL"
cd "$OUT"
rm -f storage.bin launcher.ppm fountain.ppm hello.ppm
./PocketOS-RAITH-NULL
