#!/bin/sh
set -eu
cd "$(dirname "$0")"
case "${1:-build}" in
  pio-build|pio-upload|pio-monitor|pio-flash|pio-clean)
    mode=${1#pio-}
    shift
    exec python3 ../../../scripts/tab5.py "$mode" "$@";;
  test) exec sh host-test.sh;;
  profiles) exec sh profile-build.sh list;;
  matrix) exec sh profile-build.sh all;;
  profile) [ "$#" -eq 2 ] || { echo "Usage: build.sh profile PROFILE"; exit 2; }; exec sh profile-build.sh "$2";;
  build) command -v idf.py >/dev/null || { echo 'ESP-IDF 5.5.x required: source export.sh first'; exit 2; }; exec idf.py build;;
  flash-profile|monitor-profile)
    [ "$#" -eq 3 ] || { echo "Usage: build.sh $1 PROFILE PORT"; exit 2; }
    case "$2" in default|minimal|camera-ppa|camera-ppa-offline|usb-ble|rs485-ppa|usb-ppa) ;; *) echo "Unknown profile: $2"; exit 2;; esac
    command -v idf.py >/dev/null || { echo "Export ESP-IDF v5.5.2 first"; exit 2; }
    version=$(idf.py --version)
    case "$version" in *'v5.5.2'|*'v5.5.2 '*) ;; *) echo "Requires ESP-IDF v5.5.2, got $version"; exit 2;; esac
    build="build-rc4-$2"
    test -s "$build/pocketos_tab5_native.bin" || { echo "Compile this profile first"; exit 2; }
    test -s "$build/sdkconfig" && test -s "$build/flasher_args.json" || { echo "Incomplete profile build"; exit 2; }
    test -s "$build/bootloader/bootloader.bin" && test -s "$build/partition_table/partition-table.bin" || { echo "Missing bootloader or partition table"; exit 2; }
    python3 check-profile.py "$2" "$build/sdkconfig"
    mode=${1%-profile}
    exec idf.py -B "$build" -D "SDKCONFIG=$PWD/$build/sdkconfig" -p "$3" "$mode";;
  flash|monitor) command -v idf.py >/dev/null || exit 2; mode=$1; shift; [ "$#" -eq 1 ] || { echo "Explicit serial port required: $mode /dev/ttyACM0"; exit 2; }; exec idf.py -p "$1" "$mode";;
  *) echo 'Usage: build.sh [build|test|profiles|matrix|profile NAME|flash-profile PROFILE PORT|monitor-profile PROFILE PORT|flash PORT|monitor PORT|pio-build|pio-upload|pio-monitor|pio-flash|pio-clean]'; exit 2;;
esac
