#!/bin/sh
set -u

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
CHECKSUM=$(cut -c1-12 "$ROOT/PUBLIC_API.sha256")
FILES="PocketOS_API_$CHECKSUM.md PocketOS_$CHECKSUM.md PocketOS_CHEATSHEET.md"

python3 "$ROOT/tools/generate_release_docs.py" >/dev/null || exit 1
FIRST=""
for FILE in $FILES; do
    FIRST="$FIRST $(sha256sum "$ROOT/$FILE" | awk '{print $1}')"
done
python3 "$ROOT/tools/generate_release_docs.py" >/dev/null || exit 1
SECOND=""
for FILE in $FILES; do
    SECOND="$SECOND $(sha256sum "$ROOT/$FILE" | awk '{print $1}')"
done
[ "$FIRST" = "$SECOND" ] || {
    echo "ERROR: generated release documentation is not reproducible"
    exit 1
}
echo "PocketOS generated documentation: REPRODUCIBLE"
