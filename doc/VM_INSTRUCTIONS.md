# PVM1 instruction reference

PVM1 is PocketOS's native bytecode VM, separate from RAITH, WebAssembly and POS
scripts. The original four opcodes remain. The extension adds typed Registry
access through the Application ABI, system/display queries, graphics dispatch and
bounded control flow. It does not expose every contract, peripheral, IO operation
or Store package.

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
The host can lower the budget. Errors terminate execution without rolling back
earlier effects. This is an instruction bound, **not** a real-time guarantee for
host callbacks. A failed VM must be explicitly reloaded/revalidated to run again.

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

New graphics primitives require coordinates in [-4096,4096]; extents at most
4096; positive rectangle width/height; radius at most half both sides; filled is
0 or 1. The existing graphics ABI provides clip/raster semantics. TEXT keeps
signed 16-bit coordinates and a 255-byte text limit.

SYS_GET selector: 0 capabilities, 1 millis, 2 micros, 3 display width, 4 display
height. These return 32-bit values (widened where necessary). For actual 64-bit
Timer values use SYS_TIME64, which checks the appended callback's own presence
and propagates missing-provider errors. It never silently widens a wrapping
32-bit value. An old ABI table still supports the original selectors.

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

Host table versions, sizes and selected callbacks are checked. ABI failures
halt with HostFailure and retain the original PocketOSAbiStatus in
vm.host_status (including permission denial, capability missing, not found and
backend failure). Invalid cells fail with InvalidValue. No raw IO, launch,
reset, hardware commands or permission elevation are implemented.

## Verification

    c++ -std=c++17 -Wall -Wextra -Werror -pedantic -Isrc tests/vm_contract_bridge.cpp src/vm/vm.cpp -o /tmp/pocketos_vm_contract_bridge
    /tmp/pocketos_vm_contract_bridge

The host fixture exercises legacy encoding, owned code, typed roundtrips,
permissions, host errors, bounds, malformed instruction streams, integer
arithmetic, branches, budget exhaustion, graphics arguments and append-only
Timer64 ABI compatibility. It verifies interpreter/host-dispatch behavior, not
physical hardware or platform support.
