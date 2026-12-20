#!/bin/sh
set -u

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
VERSION=$(sed -n 's/^#define POCKETOS_VERSION_STRING "\([^"]*\)"/\1/p' "$ROOT/src/pocketos/version.h")
DIST="$ROOT/dist"
ARCHIVE="$DIST/PocketOS-$VERSION-source.zip"

[ -n "$VERSION" ] || { echo "ERROR: canonical version missing"; exit 1; }
[ -z "$(git -C "$ROOT" status --porcelain)" ] || {
    echo "ERROR: source release requires a clean git working tree"
    exit 1
}
mkdir -p "$DIST"
git -C "$ROOT" archive --format=zip --prefix="PocketOS-$VERSION/" \
    --output="$ARCHIVE" HEAD || exit 1
python3 "$ROOT/tools/verify_release_archive.py" "$ARCHIVE" || exit 1
sha256sum "$ARCHIVE" >"$ARCHIVE.sha256"
echo "Source package: $ARCHIVE"
cat "$ARCHIVE.sha256"
