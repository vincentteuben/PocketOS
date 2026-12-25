# Native PVM1 application lifecycle

The existing [PVM1 interpreter](../src/vm/vm.cpp) now has a reusable,
fixed-allocation native adapter (`PocketOSVmInstance` in
[`runtime/vm_instance.h`](../src/runtime/vm_instance.h)). Its generic
[`PocketOSAppInstance`](../src/runtime/app_instance.h) backend is `PvmPackage`,
not `PosPackage`. The old POS textual-package rules and Store preview format
are unchanged. This is native integration infrastructure, not an installer or
an automatic conversion of all Store entries to PVM1.

## Native integration

The trusted native app owns one adapter at a stable address. The adapter owns
its validated PVM1 code and VM RAM, not the source download buffer. The owning
PocketOS instance, optional native policy/integrator state and ABI tables must
outlive the adapter. Bind only after successful Core initialization, and drive
it synchronously on Core's application lifecycle. Never share an instance
between threads or schedule it while another native app owns the frame.

A minimal valid package clears the display on Init, and halts on all other
entrypoints. The following example is for the native integrator **of the
already registered `HELLO` app**; it does not register a new app, install a POS
package or alter the existing `HELLO` implementation. Use the actual registered
ID of your own app in production.

```cpp
#include "runtime/vm_instance.h"

static PocketOSVmInstance runtime;
static constexpr uint8_t sample[] = {
    'P','V','M','1',
    0,0,          // memory size = 0
    5,0,          // code body size = 5
    0,0, 4,0, 4,0, 4,0, // Init, Update, Event, Exit offsets
    1,0x1f,0x00,0, // clear RGB565 blue, HALT
    0              // shared no-op HALT
};

// Called after Core initialization while integrating the registered app.
bool bind(PocketOS& os) {
    return runtime.load(os, "HELLO", sample, sizeof(sample));
}

// Called from native app callbacks while HELLO is on screen.
bool init()   { return runtime.start(); }
bool update() { return runtime.update(); }
bool on_event(uint32_t type, int16_t x, int16_t y) {
    PocketOSAbiEvent event{};
    event.struct_size = sizeof(event);
    event.type = type; event.x = x; event.y = y;
    return runtime.event(event);
}
bool exit()   { return runtime.stop(); }
```

A lifecycle callback is successful only if that bytecode invocation reaches
HALT before its instruction or time budget (256 instructions and 4000 µs by default). `start()` calls VM instantiate once;
RAM persists across Update/Event/Exit. Invalid lifecycle order is rejected.
`stop()` runs Exit once; once exited, load again before starting. A bytecode
fault is sticky until reload; Exit is not executed after a fault. This avoids
running additional untrusted bytecode to recover from failed execution. A bounded
File scope owns at most one live native stream per adapter and one active lease
per Core. It is activated only while this VM is executing. Faults, Exit, reload, abandonment
and destruction release any remaining stream/socket without executing more bytecode.
Cleanup is best-effort; explicitly call File.close and check its result to
observe flush/close errors. The native owner handles its own error UI and
should call `stop()` before the native app leaves. Core holds at most one
active native VM instance, runs the normal app exit callback and abandons
any remaining adapter at an app switch. `abandon()` is a trusted host method
which deliberately does not run the VM's Exit bytecode, relinquishes its leases,
and requires reload before reentry. It cannot be used reentrantly while bytecode
is executing. The owning OS and provider
must outlive the adapter, including its native stream cleanup.

`instance()` and `abi()` also expose the generic app-instance callbacks; the
adapter rejects descriptor copies, a different ABI identity or replacement ABI
tables. The app ID comes from the **native integrator**, not the bytecode,
filename, or an untrusted manifest. Unknown IDs are not accepted. The adapter
also checks that the registered app is current when executing any entrypoint.
The generic `definition` points to the VM's validated body, not a PVM1 package
header or a borrowed pointer.

## Registry access and policy

The VM dispatches service operations through the same C Application ABI as
native apps. The default instance policy is a finite list of non-sensitive
telemetry reads and denies every Registry write. The exact list is in
[`vm_instance.cpp`](../src/runtime/vm_instance.cpp). It includes selected VIDEO,
AUDIO, DATETIME, ORIENT, POWER, STORAGE, SYSINFO and HARDWARE keys; hardware
readiness keys still need checking, and keys may return NOT_FOUND depending on
target and update cadence. No projection (`SYSREG`, which traverses layers),
identity, logs, network details, global raw input counters or microphone levels
are exposed by default. Accelerometer legacy g values remain distinct from SI
`*_mps2` keys.

A trusted native integrator may supply an explicit policy callback and opaque
native context to `load`. This replaces the default permission list and is not
available from VM code. It must reject every operation it has not explicitly
reviewed. For example, permit a reviewed app to read and set only AUDIO/volume:

```cpp
#include <string.h>

bool volume_policy(void*, bool, const char* service, size_t sn,
                   const char* key, size_t kn) {
    return sn == 5 && kn == 6 && memcmp(service, "AUDIO", sn) == 0 &&
           memcmp(key, "volume", kn) == 0;
}
// runtime.load(os, registered_id, package, size, volume_policy);
```

Even when an operation is authorized by the callback, Core's typed control
schema still checks the exact key, value type, range and provider. An
out-of-range volume (101) therefore fails and is not written. Never approve
arbitrary package-selected permissions. CONTRACT_CALL is a separate, opt-in operation allowlist, not a way to bypass
Registry permissions. No raw host pointer, arbitrary app launch or IPC invocation
is exposed.

## Contract-call policy

The trailing optional `PocketOSVmContractPolicy` callback passed to
`PocketOSVmInstance::load` is independent of the Registry policy and defaults
to denial of all operation IDs. A trusted integrator can enable an explicitly
reviewed operation:

```cpp
#include "abi/contract_operations.h"

bool timer_only(void*, uint16_t operation) {
    return operation == POCKETOS_CONTRACT_TIMER_MILLIS;
}
// runtime.load(os, registered_id, package, size, nullptr, nullptr,
//              timer_only, nullptr);
```

This does not guarantee a provider or override native permissions. The VM
returns recoverable ABI status and output length for each call. Privileged
bootloader and reset/shutdown requests are never dispatched from bytecode.
The [operation reference](VM_CONTRACT_OPERATIONS.md) lists all 87 stable IDs,
wire layouts where implemented, explicit capability gaps and generated examples.
For File operations, only the registered VM owner can use its returned token;
there is no pointer transport or general handle API for native callers.
Use U8_GET to check the File::Result byte after ABI status OK; the packed u32
token or count starts at output offset +1. A direct native client without a
VM file scope receives CAPABILITY_MISSING for scoped File calls.

The full instruction layout is in [VM_INSTRUCTIONS.md](VM_INSTRUCTIONS.md).
Actual Core/ABI integration tests live in
[`tests/vm_instance.cpp`](../tests/vm_instance.cpp); the hardware interfaces and
physical adapters remain separately qualified. The native Store/Launcher still
needs a reviewed package provenance/registration path, explicit permissions,
lifecycle ownership, per-app storage limits and distribution format before it
may install and execute downloaded PVM1 packages. This sprint does not relax
that boundary.

## Exact optional native contract backends

All 79 non-privileged operation IDs have a native wire route; the six
Bootloader operations and two destructive System operations remain hard denied.
`PocketOSContractBackends` borrows typed frozen contract implementations from
a trusted native platform. The included headers are byte-identical snapshots
of the Contracts pin; FAST checks their blob IDs. No C++ interface pointer,
padding, native socket handle or callback address is accessible to bytecode.

Enable the extended dispatcher with `POCKETOS_CONTRACT_BACKENDS=1` on a
platform that supplies those interfaces. FAST and RAITH NULL enable it
automatically. RAITH NULL is an explicitly simulated machine, not a physical
sensor or network qualification. Its independent console, keyboard and
microphone queues do not consume the kernel shell's queues. The native Linux
console also enables exact backends for its explicitly available RAM storage,
clock, memory and dedicated Console. Other targets
return CAPABILITY_MISSING when the exact provider is absent; the existing
registry and native routes remain available.

App policy is deny-by-default; extended device access additionally needs
Peripherals, network and socket calls need Network, and scoped filesystem
mutations need both StorageRead and StorageWrite. Camera capture never
returns a partial frame: a full frame larger than the current bounded PVM1
payload returns BUFFER_TOO_SMALL before capture. The HTTP bridge carries a
binary response and explicit status code, with a native 1–1000 ms timeout
range. PVM clamps that request before dispatch to the remaining execution
slice in whole milliseconds; it does not dispatch if less than 1 ms
remains. Each VM invocation checks its monotonic trusted clock around native
operations and during pure bytecode, records diagnostics, and faults with
TimeBudgetExceeded when exhausted. A synchronous provider that blocks beyond
its own timeout cannot be preempted by this interpreter.
A live socket token is local to the same VM lifecycle, supports one native
socket lease, rejects stale/foreign tokens and closes on fault, stop or
destruction. Filesystem rename/list/remove stay beneath the app namespace. Filesystem.update
requires the platform's explicit safe replacement hook (old data retained on
reported failure). Linux RAM storage and the pinned RAITH image/RAM providers
implement it; legacy stream-only providers report CAPABILITY_MISSING instead
of truncating the existing file. This is not a guarantee of persistence across
power loss.

Run `sh build.sh fast` for the real Core fixture, all generated packages,
permission/shape/overflow tests and the scoped socket sequence.
Run `sh build.sh raith-null` (see the RAITH NULL target README for current
invocation) for the virtual providers and loopback acceptance. Physical
hardware and larger camera/display buffers require separate qualification.

Start with the [assembler and complete button example](PVM_QUICKSTART.md) and
check [operation availability by target](VM_TARGET_CAPABILITIES.md).
