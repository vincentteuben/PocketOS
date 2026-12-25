# PVM1 developer quickstart

PVM1 is PocketOS's small native bytecode VM, separate from ATUM/RAITH, WASM
and the Store's preview/package format. It runs only in an explicitly
trusted native host. You can start with the actual Linux kernel and a
terminal: no SDL, display, device, credentials or separate assembler
installation required.

## Your first five minutes

From the repository root on Linux, with git, a C++17 compiler, make and Python 3:

```sh
sh build.sh fast
sh build.sh linux-console build
python3 tools/pvm_asm.py examples/pvm/button.pvmasm -o /tmp/button.pvm
./build/linux_console/PocketOS
```

Alternatively run PlatformIO's `pio run -e linux_console -t pocketos_run`.
The assembly file is a complete single-button program: on each Tap it updates a
persistent press counter, records the latest event fields and writes CLICK to
its dedicated guest Console. A swipe records fields, but does not press the
button. The example runs without physical touch input.

At the PocketOS prompt:

```text
vmcheck
vm allow 24
vm load /tmp/button.pvm
vm start
vm tick
vm event 0 17 20
vm event 1 4 5
vm event 0 -12 23 -4 5 630
vm mem 0 40
vm mem 48 8
vm output
vm stop
vm status
```

`vmcheck` is the isolated PVM1 interpreter smoke checker, not a physical-device
test. The full event syntax supplies type, x, y, dx, dy and duration in
milliseconds; the short form sets the last three fields to zero. Type 0
is Tap, 1 SwipeLeft. The supported native event numbers follow
[PocketOSEventType](../src/pocketos/app.h).

Check the expected results:

- Memory at 0 contains `02 00 00 00` (two taps); at 12 and 16 it contains
  signed -12 and 23; at 20/24/28 it contains -4, 5 and 630.
- Memory at 48 is the 8-byte Contract result: `00 00 00 00 04 00 00 00`
  (ABI OK, four output bytes). At 32 the Console.write result is 5, the
  actual number of accepted bytes; at 36 the guest's delivery-success flag is 1.
- `vm output` shows exactly 10 bytes:
  `43 4c 49 43 4b 43 4c 49 43 4b` (CLICKCLICK).
- Status reports the VM state, ABI result, last attempted code-body PC,
  opcode, instruction count and elapsed microseconds when a clock exists.
  The Exit entry halts normally.

Without the explicit Console.write grant, the sample still counts presses
but the Contract result is PERMISSION_DENIED. No bytecode can grant its own
permissions. The trusted VMHOST has no graphics, audio or network provider;
use the [capability matrix](VM_TARGET_CAPABILITIES.md) to choose operations.
For an actual graphical native app integration, assemble
[graphics_button.pvmasm](../examples/pvm/graphics_button.pvmasm) and bind
the package through the [native lifecycle](VM_RUNTIME.md). It uses one
full-screen press action and changes the visible button after Tap. This
example is source/assembly-checked, not an installed app or a hardware-tested
graphic; an integrator owns routing and hit testing.

## Assembler syntax

`tools/pvm_asm.py` is a dependency-free two-pass assembler for the entire PVM1
instruction set. Its input is UTF-8 text with one instruction per line (optional
`label:` prefix), `#` comments, decimal or `0x` hexadecimal integer literals, and
quoted strings. Mnemonics are case-insensitive; labels and Contract operation names
are case-sensitive. Declare memory once before code and all four lifecycle
entries. Multiple entries may share one HALT instruction.

```text
.memory 16
.entry init init
.entry update tick
.entry event idle
.entry exit idle

init:
    U32_CONST 0 0
    U32_CONST 4 1
    HALT
tick:
    ADD_U32 0 0 4
    HALT
idle:
    HALT
```

Run `python3 tools/pvm_asm.py source.pvmasm -o /tmp/app.pvm`.
The assembler resolves branch labels (not raw code offsets), checks known
opcodes and operands, spans and payload lengths, and emits the canonical
little-endian package. The interpreter independently validates the bytes
when loading and again at runtime. There are no macros, includes, external
symbols, heap allocation or arbitrary native calls.

Use names from the [instruction reference](VM_INSTRUCTIONS.md), with
operands separated by whitespace. For special forms:

- `TEXT x y size color "text"` (automatic UTF-8 length)
- `REG_GET dst SERVICE key`, `REG_SET src SERVICE key` (automatic lengths)
- `VALUE_CONST dst empty|bool|int|float|string value` (no value for empty)
- `SYS_GET dst capabilities|millis|micros|width|height`
- `SYS_TIME64 dst millis|micros`
- `EVENT_GET dst type|x|y|dx|dy|duration_ms`
- `JUMP label`, `JZ address label`
- `CONTRACT_CALL Timer.millis 0 0 8 8 0` would overlap the result record
  and is intentionally rejected. Use disjoint spans, e.g.
  `CONTRACT_CALL Timer.millis 0 0 0 8 8` with 16-byte VM memory; the last
  argument designates the eight-byte ABI result record.

Contract names or numeric IDs are accepted; all 87 reference samples can
also be built with `tools/pvm_contract_examples.py --operation NAME --output /tmp/sample.pvm`.
The bytecode does not supersede per-operation policy or target availability.

## Bounds and diagnostics

The package remains at most 768 bytes, 512 bytes of VM RAM, with up to 256
instructions and a default 4000 microsecond time slice per lifecycle
invocation. The host can lower the limits. The deadline is checked around
native calls and during pure bytecode. It cannot interrupt an already
running synchronous provider; native callbacks must themselves be bounded.
HTTP timeout is clamped to available whole milliseconds; there is no
HTTP dispatch when less than 1 ms remains. A timeout is a sticky VM fault,
not rollback or a promise of physical real-time scheduling. A native app
switch abandons any still-active VM without executing guest Exit and closes
its native File/Socket leases.

Use `vm status` after errors, inspect the reported PC in the [wire format](VM_INSTRUCTIONS.md),
and reload the package before restarting a faulted instance. Contract-call
ABI errors are recoverable data; check the status record even after a
successful lifecycle HALT.

For reference: [87 Contract operations](VM_CONTRACT_OPERATIONS.md) ·
[target capability matrix](VM_TARGET_CAPABILITIES.md) ·
[Linux console commands](../src/platform/linux_console/README.md) ·
[native lifecycle](VM_RUNTIME.md).
