#!/bin/sh
set -eu
TARGET=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ROOT=$(CDPATH= cd -- "$TARGET/../../../.." && pwd)
cd "$ROOT"
WEB="$ROOT/src/platform/atum/web"
OUT="$ROOT/src/platform/atum/build/interactive"
mkdir -p "$OUT"
rm -f "$OUT/pocketos.html" "$OUT/hidpi/pocketos.html"
# Keep the accepted FOUNTAIN target and its pin checks unchanged.
WEB_BUILD_DIR="$OUT/base" sh "$WEB/build.sh"
cp "$OUT/base/burner.wasm" "$OUT/base/raith.wasm" "$OUT/"
ROOT=.
. ./src/sources.sh
CORE=$POCKETOS_CORE_SOURCES
compile_guest() {
    destination=$1
    shift
    # Keep the 1 MiB BOOT contract, complete app catalogue and fast renderer.
    # Size-optimize OS orchestration, diagnostic UI, native ABI/VM, boot
    # and low-frequency services. Graphics, SILK, animation, input/audio/video
    # drivers, games and RIDDIM retain existing -O2.
    # Strip the guest and compact padded WASM code relocations at link time.
    # This saves storage without changing the resource assets, contracts or
    # hot renderer. The same pinned boot budget applies to both sizes.
    objects=""
    hot_sources=""
    mkdir -p "$destination/app-objects"
    for source in $CORE $POCKETOS_APP_SOURCES $POCKETOS_RUNTIME_SOURCES $POCKETOS_RESOURCE_SOURCES \
        src/drivers/video.cpp src/drivers/input.cpp src/drivers/audio.cpp src/drivers/storage.cpp src/drivers/sensors.cpp src/drivers/network.cpp src/drivers/register.cpp \
        src/services/video.cpp src/services/input.cpp src/services/audio.cpp src/services/storage.cpp src/services/theme.cpp src/services/logging.cpp src/services/datetime.cpp src/services/orientation.cpp src/services/power.cpp src/services/network.cpp src/services/register.cpp; do
        case "$source" in
            */core/boot.cpp|*/core/console.cpp|*/core/context.cpp|*/core/contexts.cpp|*/core/pocket_os.cpp|*/core/bridge.cpp|*/core/registry.cpp|*/core/logging.cpp|*/runtime/*|*/vm/*|*/apps/*|*/resources/*|src/drivers/storage.cpp|src/drivers/sensors.cpp|src/drivers/network.cpp|src/drivers/register.cpp|src/services/storage.cpp|src/services/theme.cpp|src/services/logging.cpp|src/services/datetime.cpp|src/services/orientation.cpp|src/services/power.cpp|src/services/network.cpp|src/services/register.cpp)
                case "$source" in
                    */riddim/*|*/fountain/*|*/fenix/*|*/flappy/*|*/groveguard/*|*/pocket_cube/*|*/spectacle/*|*/animation/*|*/launcher/*)
                        hot_sources="$hot_sources $source"; continue ;;
                esac
                object="$destination/app-objects/$(printf '%s' "$source" | tr '/' '_').o"
                "${CXX:-clang++}" --target=wasm32 -std=c++17 -Oz -ffreestanding -fno-exceptions -fno-rtti \
                    -fno-threadsafe-statics -fno-use-cxa-atexit -nostdlib -ffunction-sections -fdata-sections \
                    "$@" -DPOCKET_OS_FREESTANDING=1 -I"$TARGET" -I"$WEB" -Isrc -c "$source" -o "$object"
                objects="$objects $object" ;;
            *) hot_sources="$hot_sources $source" ;;
        esac
    done
"${CXX:-clang++}" --target=wasm32 -std=c++17 -O2 -ffreestanding -fno-exceptions -fno-rtti \
    -fno-threadsafe-statics -fno-use-cxa-atexit -nostdlib -ffunction-sections -fdata-sections \
    "$@" -DPOCKET_OS_FREESTANDING=1 -I"$TARGET" -I"$WEB" -Isrc $hot_sources $objects \
    "$TARGET/pocketos.cpp" "$TARGET/allocator.cpp" "$WEB/runtime.cpp" -Wl,--no-entry -Wl,-z,stack-size=262144 -Wl,--export-memory -Wl,--strip-all -Wl,--compress-relocations \
    -Wl,--export=__wasm_call_ctors -Wl,--export=kernel -Wl,--export=pocket_frame \
    -Wl,--export=pocket_suspend_audio -Wl,--export=pocket_width -Wl,--export=pocket_height -Wl,--export=pocket_pixels -Wl,--export=pocket_blits -Wl,--export=pocket_active \
    -Wl,--export=pocket_keyboard_present -Wl,--export=pocket_text_focus -Wl,--export=pocket_text_key -Wl,--export=pocket_keys -Wl,--export=pocket_action -Wl,--export=pocket_input_probe -Wl,--export=pocket_touch -Wl,--export=pocket_count -Wl,--export=pocket_alert -Wl,--export=pocket_transition_active \
    -Wl,--export=pocket_network_status -Wl,--export=pocket_power_percent -Wl,--export=pocket_power_charging -Wl,--export=pocket_imu_ready -Wl,--export=pocket_imu_roll -Wl,--export=pocket_heap_test -Wl,--export=pocket_perf_complete -Wl,--export=pocket_clock_text -Wl,--export=pocket_ipc_payload -Wl,--export=pocket_reset -Wl,--export=pocket_command_buffer -Wl,--export=pocket_command \
    -o "$destination/pocketos.wasm"
}
check_boot_budget() {
    raith_bytes=$(wc -c < "$1/raith.img")
    pocket_bytes=$(wc -c < "$1/pocketos.img")
    printf 'ATUM BOOT budget: RAITH %s/4096 bytes; PocketOS %s/1044480 bytes\n' "$raith_bytes" "$pocket_bytes"
    if [ "$raith_bytes" -gt 4096 ] || [ "$pocket_bytes" -gt 1044480 ]; then
        echo 'ATUM BOOT image exceeds pinned 1 MiB storage layout' >&2
        exit 1
    fi
}
compile_guest "$OUT"
python3 "$WEB/render.py" "$OUT" --pack
check_boot_budget "$OUT"
node "$TARGET/audio-test.cjs"
node "$TARGET/test.cjs" "$OUT"
python3 "$TARGET/render.py" "$OUT"
printf 'Interactive candidate: %s\n' "$OUT/pocketos.html"


# Optional browser profile: separate real native framebuffer and matching RAITH
# kernel. Retain the checked original upstream source; only dimensions change.
HD="$OUT/hidpi"
mkdir -p "$HD"
DEPS=${WEB_DEPS_DIR:-"$OUT/base/deps"}
test -f "$OUT/base/raith.cpp"
sed 's/W=800,H=480/W=1600,H=960/' "$OUT/base/raith.cpp" > "$HD/raith.cpp"
grep -q 'W=1600,H=960' "$HD/raith.cpp"
cp "$OUT/burner.wasm" "$HD/"
"${CXX:-clang++}" --target=wasm32 -std=c++17 -O2 -ffreestanding -fno-exceptions -fno-rtti -nostdlib \
     -I"$DEPS/raith/include" -I"$DEPS/raith/llm/freestanding" -I"$DEPS/contracts" \
     "$HD/raith.cpp" -Wl,--no-entry -Wl,--export-memory -Wl,--strip-all \
     -Wl,--export=kernel -Wl,--export=raith_frame -Wl,--export=raith_width \
     -Wl,--export=raith_height -Wl,--export=raith_pixels -o "$HD/raith.wasm"
compile_guest "$HD" -DPOCKETOS_WEB_HIDPI=1
python3 "$WEB/render.py" "$HD" --pack
check_boot_budget "$HD"
node "$TARGET/hidpi-test.cjs" "$HD"
python3 "$TARGET/render.py" "$HD" --hidpi
printf 'Interactive native HiDPI candidate: %s\n' "$HD/pocketos.html"
