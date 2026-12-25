# PVM1 instruction reference

PVM1 is PocketOS's native bytecode VM, separate from RAITH, WebAssembly and POS
scripts. The original four opcodes remain. The extension adds typed Registry
access through the Application ABI, system/display queries, graphics dispatch and
bounded control flow. CONTRACT_CALL identifies every frozen hardware contract
operation, while individually permission-gated native routes, unavailable
capabilities and host-only privileged operations remain distinct. It is not
a Store package installer. Assemble a package and try the real Linux console
using the [developer quickstart](PVM_QUICKSTART.md).

## Package and lifecycle

A binary package occupies at most 768 bytes, including this 16-byte header. All
integers are little endian.

| Offset | Type | Meaning |
|---:|---|---|
| 0 | 4 bytes | ASCII PVM1 |
| 4 | u16 | Linear memory size (0–512 bytes) |
| 6 | u16 | Code size (1–752 bytes); exactly the remaining package bytes |
| 8 | u16 | Init entry, relative to beginning of code |
| 10 | u16 | Update entry |
| 12 | u16 | Event entry |
| 14 | u16 | Exit entry |

Code is copied into VM-owned bounded storage at load. All bytes must decode as
complete instructions; entry points and jumps must target instruction starts,
never operands or literal strings. Every implicit fallthrough stays within code.
Loops are legal, but consume the same instruction budget as any other program.

The host instantiates zero-filled VM memory once; memory persists between halted
lifecycle calls. Each call may execute at most 256 instructions including HALT.
The host can lower the instruction and 4000 µs default time budgets. The VM
checks the clock during pure bytecode and before/after native calls; a trusted
monotonic clock may be supplied independently of the guest-visible Timer ABI.
The native dispatcher refuses host callbacks when no usable clock exists
(Contract calls return CAPABILITY_MISSING normally). Pure arithmetic and
control flow may still use the instruction limit without native calls.
Http.get is bounded to remaining whole milliseconds; with less than 1 ms
remaining it faults rather than dispatching. The guest timeout argument is
not modified. A time overrun yields TimeBudgetExceeded. The VM cannot interrupt
a synchronous callback already in progress, so this is not physical hard
real-time preemption. Errors terminate execution without rolling back
earlier effects. A failed VM must be explicitly reloaded/revalidated to run again.

## Opcodes

Addresses a, dst, lhs, rhs are u16 byte offsets in VM memory. Jump target is
a u16 code offset. RGB565 colours are u16. Coordinates are signed i16.

| Opcode | Name | Operands (after opcode) | Semantics |
|---|---|---|---|
| 00 | HALT | none | End lifecycle invocation |
| 01 | CLEAR | u16 color | graphics.clear |
| 02 | TEXT | i16 x, i16 y, u8 size (0/1/2), u16 color, u8 length, text bytes | graphics.text |
| 03 | EVENT_X | u16 dst | Store event x as i16 LE, zero if no event |
| 04 | REG_GET | u16 dst, u8 service_len, u8 key_len, service bytes, key bytes | Read typed service into 44-byte cell through services.get |
| 05 | REG_SET | u16 a, u8 service_len, u8 key_len, service bytes, key bytes | Write typed cell through services.set |
| 06 | VALUE_CONST | u16 dst, u8 type, typed literal (below) | Set a 44-byte cell |
| 07 | SYS_GET | u16 dst, u8 selector | Write LE u32 system query result |
| 08 | INVALIDATE | none | system.invalidate |
| 09 | U32_CONST | u16 dst, u32 value | Store raw LE u32 |
| 0A | ADD_U32 | u16 dst, u16 lhs, u16 rhs | Add modulo 2^32 |
| 0B | SUB_U32 | u16 dst, u16 lhs, u16 rhs | Subtract modulo 2^32 |
| 0C | JUMP | u16 target | Unconditional jump |
| 0D | JZ | u16 a, u16 target | Branch when raw u32 at a equals zero |
| 0E | PIXEL | i16 x, i16 y, u16 color | graphics.pixel |
| 0F | LINE | i16 x0, i16 y0, i16 x1, i16 y1, u16 color | graphics.line |
| 10 | RECT | i16 x, i16 y, u16 width, u16 height, u16 color, u8 filled, u16 radius | graphics.rect |
| 11 | CIRCLE | i16 x, i16 y, u16 radius, u16 color, u8 filled | graphics.circle |
| 12 | SYS_TIME64 | u16 dst, u8 selector (0 millis, 1 micros) | Write LE u64 from optional system.millis64/micros64 |
| 13 | CONTRACT_CALL | u16 operation, u16 input address, u16 input length, u16 output address, u16 output capacity, u16 result address | Invoke a stable frozen Contract ID; write recoverable ABI status and actual output length into an 8-byte result record |
| 14 | U8_GET | u16 dst, u16 src | Zero-extend the byte at src into a raw LE u32 at dst (source read first, so aliasing allowed) |
| 15 | EVENT_GET | u16 dst, u8 selector | Write a complete LE u32 event field; 0 type, 1 x, 2 y, 3 dx, 4 dy, 5 duration_ms |

New graphics primitives require coordinates in [-4096,4096]; extents at most
4096; positive rectangle width/height; radius at most half both sides; filled is
0 or 1. The existing graphics ABI provides clip/raster semantics. TEXT keeps
signed 16-bit coordinates and a 255-byte text limit.

EVENT_GET uses the [native ABI event](../src/abi/application.h).
Coordinates and deltas sign-extend their i16 value into a 32-bit two's
complement word; type and duration are unsigned. With no event, the field
is zero. Type 0 is Tap, not an absence marker; use the Event lifecycle entry
to handle input. The original EVENT_X opcode retains its exact i16 layout.
The event numbering is defined by [PocketOSEventType](../src/pocketos/app.h).

SYS_GET selector: 0 capabilities, 1 millis, 2 micros, 3 display width, 4 display
height. These return 32-bit values (widened where necessary). For actual 64-bit
Timer values use SYS_TIME64, which checks the appended callback's own presence
and propagates missing-provider errors. It never silently widens a wrapping
32-bit value. An old ABI table still supports the original selectors.

## Contract calls (opcode 13)

See the [complete operation and wire-format reference](VM_CONTRACT_OPERATIONS.md) for all 87 IDs and generated standalone examples. The ID is an append-only enum in [contract_operations.h](../src/abi/contract_operations.h), not a pointer or a selector for arbitrary native code. An unknown ID is an invalid instruction. Input, output and the 8-byte result record must reside inside the declared VM memory and their nonempty spans must be disjoint; empty spans may use the end of memory. The host can neither borrow nor keep a VM span beyond the synchronous call.

| Result record relative offset | Encoding | Meaning |
| ---: | --- | --- |
| 0 | i32 LE | PocketOSAbiStatus (0 OK, negative failure status) |
| 4 | u32 LE | Actual output bytes; zero on any failed call |

Only a trusted native integrator can authorize a call. No policy means deny every ID; bootloader and reset/shutdown operations always return PERMISSION_DENIED, even if a supplied policy returns true. The optional append-only Application ABI Contract table is discovered by size/version. A legacy table or missing callback reports CAPABILITY_MISSING without breaking older bytecode. Native providers also validate payloads, permissions and capability. The unused output tail is zero on success, and the entire output span is zero on failure.

Unlike a fault in an earlier ABI opcode, a reported contract-call status is a **normal result**, so a program can branch on it using JZ. Code validation failures still prevent execution. Do not ignore the status or test output alone.

Example: invoke Timer.millis (83), no input, 8 bytes output at address 128, record at 504. The 14 byte body comprises CONTRACT_CALL and HALT:

    13 53 00 00 00 00 00 80 00 08 00 f8 01 00

This body needs a 512-byte VM and permission for operation 83. Generate the complete package, including lifecycle offsets, with:

    python3 tools/pvm_contract_examples.py --operation Timer.millis --output /tmp/timer.pvm

Never treat the result as elapsed time until status is zero.

Packed output fields such as the File::Result byte can be read with U8_GET.
For example, after a successful ABI call with output at offset 128, the
following extracts its first byte into a raw u32 at offset 64:

    14 40 00 80 00

Then JZ on offset 64 checks whether File::Result is Ok. U8_GET is not a
pointer dereference: both the four-byte destination and one-byte source must
fit inside VM memory. The source is captured before writing the destination.
For a packed u32 token/count at offset 129, a raw u32 operation may access
that unaligned address directly.

## Typed cells

A cell occupies 44 bytes. The first four are the LE Application ABI type id;
the remaining 40 are its payload, independent of host C/C++ struct layout.

| ABI type id | Type | VALUE_CONST literal | Payload in cell |
|---:|---|---|---|
| 0 | Empty | none | zeros (read/constant only; cannot write) |
| 1 | Bool | u32 0 or 1 | LE u32 |
| 2 | Int | signed i32 LE | Two's complement LE i32 |
| 3 | Float | LE IEEE-754 binary32 | LE finite binary32 bits |
| 4 | String | u8 length (0–39), non-NUL bytes | NUL-terminated string, up to 39 data bytes |

Constants and reads zero-fill unused payload bytes. Writes reject invalid type
IDs, noncanonical booleans, nonfinite floats and strings without an in-bounds
terminator. Raw u32 instructions may access payload fields at cell_address+4;
memory operations are byte-wise, bounds-checked and need no alignment. Service
names are 1–8 bytes, keys 1–39 bytes; embedded NUL is forbidden. No host pointers,
objects or handles are serialized in VM memory.

### Example: read a permitted service

The following code reads AUDIO/volume into the cell at address 0 and halts:

    04 00 00 05 06 41 55 44 49 4f 76 6f 6c 75 6d 65 00

Header (all entries 0, memory = 44, code size = 17):

    50 56 4d 31 2c 00 11 00 00 00 00 00 00 00 00 00

This requires a trusted runtime policy allowing that exact service/key and
a functioning ABI service. A missing key fails with POCKETOS_ABI_NOT_FOUND.

## Trust boundary

The low-level VM defaults to **deny both Registry reads and writes**. Only a
trusted native host can install PocketOSVm::service_policy and
service_policy_user. The callback receives counted names (not necessarily
NUL-terminated) and a write/read discriminator. It must explicitly allow the
requested operation before the VM calls the native ABI. A bytecode package
cannot supply its own policy or access the host ABI pointer. Allow-read does
not permit writing; use a narrow reviewed allowlist, not broad native access.
Native schema checks still apply to Registry writes.

Host table versions, sizes and selected callbacks are checked. Older ABI opcode failures
halt with HostFailure and retain the original PocketOSAbiStatus in
vm.host_status (including permission denial, capability missing, not found and
backend failure). CONTRACT_CALL instead returns its recoverable status record.
Invalid cells fail with InvalidValue. Each invocation reports last attempted
`last_pc` (code-body offset), `last_opcode`, `instructions_executed`
(number of decoded instructions, including HALT), `elapsed_us` and
`clock_available`. POCKETOS_VM_NO_LOCATION marks an unavailable PC or opcode.
These diagnostics are trusted native state, not guest memory or a new
bytecode capability. No raw host pointers, arbitrary native
invocation, app launch or permission elevation are available; unsafe privileged IDs
are denied.

## Verification

    c++ -std=c++17 -Wall -Wextra -Werror -pedantic -Isrc tests/vm_contract_bridge.cpp src/vm/vm.cpp -o /tmp/pocketos_vm_contract_bridge
    /tmp/pocketos_vm_contract_bridge

The host fixture exercises legacy encoding, owned code, typed roundtrips,
permissions, host errors, bounds, malformed instruction streams, integer
arithmetic, branches, budget exhaustion, graphics arguments and append-only
Timer64 ABI compatibility. It verifies interpreter/host-dispatch behavior, not
physical hardware or platform support.

The generated per-operation package fixture is [pvm_contract_examples.cpp](../tests/pvm_contract_examples.cpp),
run by FAST; it deliberately exercises an unavailable provider and does not simulate
working hardware. Native provider behavior is qualified separately.
