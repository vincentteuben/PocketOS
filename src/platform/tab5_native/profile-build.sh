#!/bin/sh
# Compile one isolated officially supported Tab5 configuration. Never flash.
set -eu
cd "$(dirname "$0")"
profiles='default minimal camera-ppa camera-ppa-offline usb-ble rs485-ppa usb-ppa'
case "${1:-}" in
  list) printf '%s\n' $profiles; exit 0;;
  all) failed=0; for p in $profiles; do sh ./profile-build.sh "$p" || failed=1; done; exit "$failed";;
  default|minimal|camera-ppa|camera-ppa-offline|usb-ble|rs485-ppa|usb-ppa) profile=$1;;
  *) echo "Usage: $0 list|all|PROFILE" >&2; exit 2;;
esac
command -v idf.py >/dev/null || { echo "BLOCKED $profile: ESP-IDF 5.5.2 not installed / exported" >&2; exit 2; }
version=$(idf.py --version)
case "$version" in *'v5.5.2'|*'v5.5.2 '*) ;; *) echo "BLOCKED $profile: requires ESP-IDF v5.5.2, got $version" >&2; exit 2;; esac
# Every named profile has an isolated SDKCONFIG. Force regeneration to ensure
# that a developer's old menuconfig does not silently override the profile.
build="build-rc4-$profile"
mkdir -p "$build"
config="$PWD/$build/sdkconfig"
rm -f "$config" "$build/sdkconfig.old"
defaults="$PWD/sdkconfig.defaults;$PWD/profiles/$profile.defaults"
idf.py -B "$build" -D "SDKCONFIG=$config" -D "SDKCONFIG_DEFAULTS=$defaults" reconfigure
python3 check-profile.py "$profile" "$config"
idf.py -B "$build" -D "SDKCONFIG=$config" -D "SDKCONFIG_DEFAULTS=$defaults" build
python3 check-profile.py "$profile" "$config"
test -s "$build/pocketos_tab5_native.elf"
test -s "$build/pocketos_tab5_native.bin"
printf 'PASS %s (%s)\n' "$profile" "$version"
sha256sum "$build/pocketos_tab5_native.bin" "$build/pocketos_tab5_native.elf"
