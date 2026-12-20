#!/bin/sh
# Build this app in PocketOS's smallest normal host target.

set -u
APP_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ROOT=$(CDPATH= cd -- "$APP_DIR/../../.." && pwd)
exec sh "$ROOT/build.sh" null
