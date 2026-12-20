#!/bin/sh
set -u

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
TESTER="${1:-}"
SOAK="${2:-0}"
[ -n "$TESTER" ] || { echo "Usage: $0 TESTER SOAK_MINUTES"; exit 2; }
[ "$SOAK" -ge 60 ] 2>/dev/null || { echo "SOAK_MINUTES must be at least 60"; exit 2; }

ITEMS="boot touch gestures home quick_actions silk_transitions portrait landscape rotation_redraw audio_tone volume microphone battery_power rtc imu level_orientation sd_read sd_write wifi http_get pos_fetch pos_run repl_serial restart launcher_catalogue fullscreen flappy_no_brakes soak"
TMP=$(mktemp)
trap 'rm -f "$TMP"' EXIT
VERSION=$(sed -n 's/^#define POCKETOS_VERSION_STRING "\([^"]*\)"/\1/p' "$ROOT/src/pocketos/version.h")
COMMIT=$(git -C "$ROOT" rev-parse HEAD) || exit 1
{
    echo "version=$VERSION"
    echo "commit=$COMMIT"
    echo "tester=$TESTER"
    echo "soak_minutes=$SOAK"
} >"$TMP"
for ITEM in $ITEMS; do
    printf '%s passed on physical Waveshare hardware? [y/N] ' "$ITEM"
    read ANSWER
    [ "$ANSWER" = "y" ] || [ "$ANSWER" = "Y" ] || { echo "Not attested: $ITEM"; exit 1; }
    echo "$ITEM=PASS" >>"$TMP"
done
mkdir -p "$ROOT/.release-evidence"
mv "$TMP" "$ROOT/.release-evidence/waveshare-hardware.env"
trap - EXIT
python3 "$ROOT/tools/verify_waveshare_evidence.py"
