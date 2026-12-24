# Contract examples — current, runnable entry points

See the [complete operation matrix](CONTRACT_COVERAGE.md) before choosing an interface. The Contracts remain platform-independent; these are PocketOS usage examples, not mock implementations of missing hardware. A failed operation or missing provider must not be interpreted as physical zero, a successful command or a working peripheral.

## Run the existing examples and executable tests

From the repository root:

```sh
python3 tools/check_contract_coverage.py --check
sh build.sh fast
```

FAST exercises the real Core, Registry, Application ABI, PVM1 and graphics. The [Foundation test source](../tests/foundation/unit.cpp) contains examples named `ContractRegistry_SensorReadinessAndSIUnits`, `ContractRegistry_ConnectionStateIsNotDriverReadiness`, `ContractTimer_Exact64BitProviderOrExplicitCapabilityMissing`, `ApplicationABI_CanonicalRegistryValueAndNames`, `Registry_SchemaProjectionAndEditorSafety`, `CoreBeep_RoutesThroughAudioService`, `StorageStreams_PolicyAndUnsupportedBackend`, `Bounds_StorageAndHTTPRespectExactCallerCapacity`, `InputService_PropagatesTouchAndGenericButtons`, `Graphics_PixelAndLinesPreserveUntouchedPixels` and `Scripts_RunRepositoryFilesAndValidateVideoOutput`. Fixtures verify logic, buffer bounds and pixel expectations, not physical hardware.

For native Tab5 peripherals, the [host suite](../src/platform/tab5_native/host-test.sh) runs the production native app cartridge with a mock backend (including permission checks, RTC, PCM, camera, Wi-Fi and restricted expansion GPIO):

```sh
sh src/platform/tab5_native/host-test.sh
```

The hosted disk/resource examples exercise real OS paths using the pinned RAITH NULL guest: `sh build.sh raith-null` (see [target notes](../src/platform/raith_null/README.md) for dependencies and usage).

## Native C++ application context

These snippets belong in an app lifecycle callback with its own `PocketOSAppContext& context`; not a free-standing host program. Compile/run the linked fixtures and production apps for an executable example. Providers and permissions differ per target.

### Sensors: SI acceleration and availability

```cpp
if (context.service_bool("ORIENT", "ready", false)) {
    PocketOSValue x, y, z;
    if (context.service_read("ORIENT", "ax_mps2", x) && x.type == PocketOSValueType::Float &&
        context.service_read("ORIENT", "ay_mps2", y) && y.type == PocketOSValueType::Float &&
        context.service_read("ORIENT", "az_mps2", z) && z.type == PocketOSValueType::Float) {
        // x.f, y.f, z.f: m/s², separate service samples, not an atomic vector.
    }
}
```

Gyroscope uses `gx/gy/gz` in degrees/s; `ORIENT/rotation` is the derived orientation (lock/manual behavior is an OS extension). Native [LEVEL](../src/apps/level/level.cpp), [GYROACCEL](../src/apps/gyroaccel/gyroaccel.cpp) and [ORIENTATION](../src/apps/orientation/orientation.cpp) implement the UI examples.

### Monotonic time and power telemetry

```cpp
uint64_t elapsed_us = 0;
if (context.micros64(elapsed_us)) {
    // Exact monotonic time from an optional 64-bit platform provider.
}
if (context.service_bool("POWER", "ready", false)) {
    const int percent = context.service_int("POWER", "percent", -1);
    if (percent >= 0 && percent <= 100) {
        // Report only a provider-supplied estimate; not a calibrated guarantee.
    }
}
```

`DATETIME/ready` and `calendar_ready` independently describe time/date readiness; `SYSINFO/heap_total_bytes` and `heap_free_bytes` may return -1. See [TIME](../src/apps/time/time.cpp), [POWER](../src/apps/power/power.cpp) and [RAM](../src/apps/ram/ram.cpp).

### Display, audio control and network state

```cpp
if (context.width() > 0 && context.height() > 0) {
    context.clear(0x0000);
    context.fill_rect(10, 10, 100, 50, 0, 0x07E0);
}
context.service_set_int("AUDIO", "volume", 75); // validated control; no result from helper
if (context.service_bool("NETWORK", "connection_known", false)) {
    const bool connected = context.service_bool("NETWORK", "connected", false);
    if (connected) {
        const char* ip = context.service_string("NETWORK", "ip_address", "");
        // Borrowed context scratch string: copy immediately if needed later.
        (void)ip;
    }
}
```

For returned write status use `PocketOSAbiServiceApi::set`, not the convenience void setter; on VM the host policy and Core schema both govern writes. Browser-online is not association. Do not write Wi-Fi credentials to Registry. `INPUT` supplies semantic touch/keyboard/mouse/gamepad values; raw multitouch/HID/button/trigger contracts are not guaranteed. See [INPUT](../src/apps/input/input.cpp), [VIDEO](../src/apps/video/video.cpp), [AUDIO](../src/apps/audio/audio.cpp) and [AIR](../src/apps/air/air.cpp).

### Native Tab5 permissioned peripheral read

```cpp
namespace hw = pocketos_peripheral;
hw::Clock clock{};
const auto result = context.peripheral(hw::read(hw::Op::ClockRead, clock));
if (result.status == hw::Status::Ok) {
    // clock.year/month/day/hour/minute/second.
}
```

The actual [HARDWARE app](../src/apps/hardware/hardware.cpp) demonstrates related `ClockSet`, `PcmStart/Read/Write/Stop`, `CameraStart/Read/Stop`, Wi-Fi join/leave and restricted expansion GPIO; see the [executable integration fixture](../src/platform/tab5_native/app-integration-test.cpp). The PCM and camera formats deliberately differ from the canonical contracts, and these APIs are not PVM1 opcodes. Do not activate capture without explicit user action or use unknown/reserved pins.

### Native File and ResourceManager

Use `#include "pocketos/app_file.h"` in a native app with appropriate permissions and a provider with `storage_open`. File path is relative to the app's scoped stream namespace:

```cpp
File* f = nullptr;
if (pocket_os_open_file(context, "settings.dat", File::Mode::Read, f) == File::Result::Ok) {
    uint8_t bytes[64]{};
    uint32_t transferred = 0;
    const auto read_result = f->read(bytes, sizeof(bytes), transferred);
    const auto close_result = f->close();
    delete f;
    if (read_result == File::Result::Ok && close_result == File::Result::Ok) {
        // Consume transferred bytes; EOF may be a short read.
    }
}
```

`context.retrieve_resource(id)` returns a borrowed `const Resource*`, or nullptr. Do not free its payload or marshal its native pointer into a VM. See [FOUNTAIN](../src/apps/fountain/fountain.cpp), [STORAGE](../src/apps/storage/storage.cpp) and [filesystem/resources reference](FILESYSTEM_RESOURCES.md). `Filesystem` CRUD and raw file handles are not universally available. `Http` uses an app permission and bounded text transport; see [DOMOTICA](../src/apps/domotica/domotica.cpp) and the caller capacity fixture, not a purported raw binary Socket API.

## PVM1 and console examples

The [PVM1 instruction reference](VM_INSTRUCTIONS.md), [VM bridge executable tests](../tests/vm_contract_bridge.cpp) and [lifecycle instance fixtures](../tests/vm_instance.cpp) are runnable examples of supported typed registry access, system timer/dimensions, graphics and lifecycle, including denial and malformed-bytecode cases. Each of the 87 frozen operations now has a CONTRACT_CALL ID and runnable package; the [per-operation reference](VM_CONTRACT_OPERATIONS.md) identifies which have native bridges and which return capability missing or permission denied.

For the native interactive Console (not a PVM1 program), existing scripts are exercised by FAST and documented in [system_smoke.pos](../scripts/system_smoke.pos), [video_smoke.pos](../scripts/video_smoke.pos), [serial_smoke.pos](../scripts/serial_smoke.pos), [validation.pos](../scripts/validation.pos) and the bounded [hello.pos package](../packages/hello.pos).

### Generate and execute every Contract-call example

```sh
python3 tools/pvm_contract_examples.py --check
python3 tools/pvm_contract_examples.py --list
python3 tools/pvm_contract_examples.py --operation Display.get_resolution_x --output /tmp/display-x.pvm
sh build.sh fast
```

Use the operation name or ID in [the reference](VM_CONTRACT_OPERATIONS.md) to
emit its standalone binary package. Each package initializes its input at
offset 0, calls only on Init with output at offset 128, and writes status and
length at offsets 504 and 508 before HALT. It can be loaded by the documented
native VM integrator (with explicit policy) or run with the generated
[FAST fixture](../tests/pvm_contract_examples.cpp). The fixture uses an
explicitly unavailable provider to test the exact request, checked status,
denial and cleanup across every operation without touching hardware. For real
device actions, review the operation, app permissions, actual provider and
input first. Never send the fixture's GPIO values or credentials to a real
device blindly.

## Explicit gaps, not fabricated examples

LightSensor, Socket and Vibration still have no verified portable provider. Bootloader operations and System::reset/shutdown remain privileged host behavior. New stable IDs do not magically create hardware providers, complete filesystem/network semantics or raw pointer access. The operation reference enumerates native support and explicit capability failures separately. A failure example is useful but is not a working hardware implementation. The [operation inventory](CONTRACT_COVERAGE.md) links actual source fixtures for adapted/native operations and classifies each remaining gap; it is not permission to supply a pretend replacement implementation.
