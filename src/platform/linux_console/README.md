# PocketOS Linux console

A native Linux process which boots the same PocketOS Core and Registry with
SERIAL, SENSORS (UTC RTC only), STORAGE (RAM only), DATETIME and LOG. No SDL,
X11, Wayland, window, framebuffer, graphics boot or graphical applications.
The only registered app identity is **VMHOST**, a non-rendering native host for
the existing PVM1 application lifecycle and ABI. This is not a standalone
bootable Linux replacement or the ATUM/RAITH boot path.

## Build and run

Requires Linux, a C++17 compiler, make and Python 3 (tests). No SDL development
packages, RAITH checkout, device or graphics server.

```sh
sh build.sh linux-console          # incrementally build and run
sh build.sh linux-console build    # build only
./build/linux_console/PocketOS     # start without rebuilding
sh build.sh linux-console test     # full target regression
sh build.sh linux-console sanitize # separate sanitizer build
sh build.sh fast                   # shared FAST + cached Linux console smoke
```

PlatformIO (native 1.2.1, Linux terminal; optional telemetry disabled):

```sh
export PLATFORMIO_SETTING_ENABLE_TELEMETRY=no
pio run -e linux_console
pio run -e linux_console -t pocketos_run
pio run -e linux_console -t pocketos_test
```

The same cached shell pipeline is used by all three entry points; VS Code
PlatformIO Tasks exposes **Build PocketOS**, **Run PocketOS** and **Test
PocketOS**. Use an interactive terminal for Run. It consumes stdin/stdout;
pipes work, and EOF/exit ends the process. It is not a listening network daemon.
See [CONTROLS.md](../../../CONTROLS.md) for all terminal and command mappings.

## Explore the live kernel

```text
help
version
core status
driver list
service list
registry list
registry list /SYSINFO
registry get /version
service set SYSINFO animations false
core fps 25
reset
exit
```

Registry list prints layer, path, type and value of every existing entry in
Core, Drivers, Services and Apps. Inactive hardware services are not faked.
Writes use the existing typed service schema; producer-owned telemetry and
private VM registries remain protected. The trusted local operator can inspect
all four live registries; guest code can only access explicitly granted
service keys through the application ABI. The `core status` framebuffer count
must be zero.

## PVM1 from the terminal

```text
help vm
vm status
vm allow 83
vm call 83
vm grant read SYSINFO version
vm grant write SYSINFO target_fps
vm revoke
```

`vm call <id> [hex]` really builds and runs a bounded PVM1 program; it reports
the recoverable ABI status and actual output bytes (hex, little endian per the
wire reference). It accepts up to 128 input bytes and 376 output bytes. It is
a one-shot instance; a file token does not outlive the call. For stateful
programs, use a real package instead:

```sh
python3 tools/pvm_contract_examples.py --operation Timer.millis --output /tmp/timer.pvm
```

```text
vm allow 83
vm load /tmp/timer.pvm
vm start
vm mem 128 8
vm mem 504 8
vm tick
vm event 1 17 20
vm event 0 17 20 -4 5 630
vm stop
vm status
```

Init, Update, Event and Exit use the real VM lifecycle. Update is **manual**,
one bounded invocation per `vm tick`; memory persists until reload. A failed
load invalidates the previously inactive package. The 768-byte
package/512-byte memory/256-instruction budget is unchanged, and the VM has
a 4000 µs default time slice. `vm event <type> <x> <y> [dx dy duration_ms]`
adds optional signed deltas and elapsed event time; the short form still
works. `vm status` shows PC, opcode, instruction count and elapsed time. The operator
chooses local package files; guest code cannot open host paths. See
[VM_INSTRUCTIONS](../../../doc/VM_INSTRUCTIONS.md) and
[the 87 wire operations](../../../doc/VM_CONTRACT_OPERATIONS.md) for encodings. For a complete assembler-built interactive program,
follow the [PVM1 quickstart](../../../doc/PVM_QUICKSTART.md). The [capability
matrix](../../../doc/VM_TARGET_CAPABILITIES.md) is verified against every
Linux sample operation in FAST.

Every stable Contract ID can be attempted, not every operation can succeed on
headless Linux. Grants start empty. `vm allow all` explicitly enables all
nonprivileged IDs for trusted experiments; `vm allow none` clears the
Contract grants, and `vm revoke` clears both Contract and service grants.
Privileged bootloader/reset/shutdown IDs remain denied even with allow-all.
Registry grants name an exact service/key and direction; SYSREG projection is
never granted. Writes still pass the Core's typed schema.

- Timer: real 64-bit monotonic microseconds/milliseconds since this boot.
- Clock: UTC host time, **read-only**; setters never change the Linux clock.
- Memory: Linux `sysinfo` RAM domain, not the VM/heap or container limit.
- Console: independent 512-byte input/output buffers, exercised with
  `vm input 6869`, `vm call 22`, `vm call 23 02000000`,
  `vm call 24 6869`, `vm output`. Guest raw output is shown as hex, not
  interpreted as terminal control sequences.
- Files: bounded RAM-only virtual storage, 16 files, up to 4096 bytes each,
  scoped to VMHOST. File and filesystem operations are real; parent
  directories are implicit. Reset/exit loses files; there is no persistence. Safe `Filesystem.update`
  keeps the original RAM file on a reported replacement failure.
- Core Random and resource manager routes use the unchanged implementation.
- No display, sound, physical sensors, GPIO, camera, microphone, raw host
  keyboard, sockets or network provider. Native operations for unavailable
  hardware report missing capability or denied permission. Legacy VM graphics
  opcodes also report missing capability on no-video builds.

Use the Linux user account's normal OS privileges. This target does not accept
network clients, launch Linux shell commands, or expose host files to bytecode.
It is an operator/developer console, not an isolation boundary for untrusted
Linux users. Tests cover no graphical linkage, real CLI/TTY, reset, all 87
Contract routes, registry grants and typed writes, VM lifecycle/memory,
guest file scope, malformed packages, instruction budget and denial.
