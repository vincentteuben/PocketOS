#!/bin/sh
# PlatformIO wrapper for the Waveshare ESP32-S3 1.8" Super AMOLED target.
# Examples:
#   sh build.sh
#   sh build.sh upload
#   sh build.sh monitor
#   sh build.sh upload-monitor
# You can also invoke `pio run ...` directly in this directory.

set -u

PIO_ENV="esp32s3"

command -v pio >/dev/null 2>&1 || {
    echo "ERROR: pio not found"
    exit 1
}

echo "PocketOS target: waveshare_esp32s3_1_8_superamoled"
echo "Settings: $(pwd)/pocket_os_settings.h"

# Keep the documented legacy command deterministic. PlatformIO otherwise sees
# two targets in one run, which does not make the upload/monitor boundary clear.
if [ "$#" -eq 4 ] && [ "$1" = "-t" ] && [ "$2" = "upload" ] && \
   [ "$3" = "-t" ] && [ "$4" = "monitor" ]; then
    set -- upload-monitor
fi

case "${1:-build}" in
    build)
        [ "$#" -le 1 ] || {
            echo "ERROR: the build action does not accept extra arguments"
            exit 2
        }
        pio run -e "$PIO_ENV" || exit $?
        ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/../../.." && pwd)
        if [ -n "$(git -C "$ROOT" status --porcelain)" ]; then
            echo "Waveshare compile: PASS (dirty tree; release evidence not recorded)"
            exit 0
        fi
        VERSION=$(sed -n 's/^#define POCKETOS_VERSION_STRING "\([^"]*\)"/\1/p' "$ROOT/src/pocketos/version.h")
        COMMIT=$(git -C "$ROOT" rev-parse HEAD) || exit 1
        mkdir -p "$ROOT/.release-evidence"
        {
            echo "version=$VERSION"
            echo "commit=$COMMIT"
            echo "target=waveshare_esp32s3_1_8_superamoled"
            echo "compile=PASS"
        } >"$ROOT/.release-evidence/waveshare-compile.env"
        echo "Waveshare compile evidence recorded for $COMMIT"
        ;;
    upload)
        [ "$#" -eq 1 ] || {
            echo "ERROR: the upload action does not accept extra arguments"
            exit 2
        }
        echo "Uploading firmware..."
        exec pio run -e "$PIO_ENV" -t upload
        ;;
    monitor)
        [ "$#" -eq 1 ] || {
            echo "ERROR: the monitor action does not accept extra arguments"
            exit 2
        }
        echo "Opening serial monitor..."
        exec pio device monitor -e "$PIO_ENV"
        ;;
    upload-monitor)
        [ "$#" -eq 1 ] || {
            echo "ERROR: the upload-monitor action does not accept extra arguments"
            exit 2
        }
        echo "[1/2] Uploading firmware..."
        if ! pio run -e "$PIO_ENV" -t upload; then
            echo "ERROR: upload failed; serial monitor was not started"
            exit 1
        fi
        echo "Upload: PASS"
        echo "[2/2] Waiting for USB serial and opening monitor..."
        sleep 2
        exec pio device monitor -e "$PIO_ENV"
        ;;
    *)
        # Preserve direct PlatformIO options such as `-t clean`.
        exec pio run "$@"
        ;;
esac
