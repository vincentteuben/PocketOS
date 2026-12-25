#!/usr/bin/env python3
"""Generate and validate runnable PVM1 packages for every frozen contract ID."""
import argparse
import json
from pathlib import Path
import re
import struct
import sys

ROOT = Path(__file__).resolve().parents[1]
MANIFEST = ROOT / "doc/CONTRACT_COVERAGE.json"
HEADER = ROOT / "src/abi/contract_operations.h"
DOC = ROOT / "doc/VM_CONTRACT_OPERATIONS.md"
FIXTURE = ROOT / "tests/pvm_contract_examples.inc"

INPUT_ADDRESS = 0
OUTPUT_ADDRESS = 128
RESULT_ADDRESS = 504
MEMORY_BYTES = 512
MAX_OUTPUT = RESULT_ADDRESS - OUTPUT_ADDRESS


def le(fmt, *values):
    return struct.pack("<" + fmt, *values)


# Native wire layouts belong here. Unavailable and
# privileged operations intentionally have no promised data wire layout.
# Name: (input layout, output layout, sample input, output capacity, constraints).
NATIVE = {
    "Audio.set_volume": ("u8 percent (0..100)", "none", le("B", 75), 0,
                         "AUDIO readiness and volume provider required. Applied on service update; global mute is respected."),
    "Display.get_resolution_x": ("none", "i32 pixels", b"", 4, "Logical app framebuffer."),
    "Display.get_resolution_y": ("none", "i32 pixels", b"", 4, "Logical app framebuffer."),
    "Display.get_pixel_format": ("none", "u8 PixelFormat (16 = RGB565)", b"", 1,
                                 "Logical RGB565 framebuffer; not physical scanout format."),
    "Display.set_pixel": ("i32 x, i32 y, u32 color", "none", le("iiI", 1, 2, 0x07E0), 0,
                          "RGB565 native color; bounded logical framebuffer."),
    "Display.fill_span": ("i32 x, i32 y, i32 width, u32 color", "none", le("iiiI", 1, 2, 3, 0x07E0), 0,
                          "RGB565 native color; bounded logical framebuffer."),
    "Display.fill_rect": ("i32 x, i32 y, i32 width, i32 height, u32 color", "none",
                          le("iiiiI", 1, 2, 3, 4, 0x07E0), 0, "RGB565 native color; bounded logical framebuffer."),
    "Display.clear": ("u32 color", "none", le("I", 0x07E0), 0, "RGB565 native color."),
    "Display.get_pixel": ("i32 x, i32 y", "u32 color", le("ii", 1, 2), 4, "Native RGB565 pixel value."),
    "Display.pixels": ("none", "Complete tightly packed RGB565 bytes, MSB first", b"", MAX_OUTPUT,
                       "Copy only. Full frame must fit output, otherwise BUFFER_TOO_SMALL. Most frames exceed VM memory."),
    "File.read": ("u32 token, u32 requested capacity", "u8 File::Result, u32 transferred, data bytes",
                  le("II", 1, 4), 9, "Requires earlier successful Filesystem.open in the same VM; sample token is illustrative, use returned token."),
    "File.write": ("u32 token, data bytes", "u8 File::Result, u32 transferred",
                   le("I", 1) + b"abc", 5, "Requires writable open file in this VM; use returned token and check transferred bytes."),
    "File.seek": ("u32 token, u32 absolute offset", "u8 File::Result",
                  le("II", 1, 0), 1, "Requires open file in this VM; use returned token."),
    "File.tell": ("u32 token", "u8 File::Result, u32 offset", le("I", 1), 5, "Requires open file in this VM; use returned token."),
    "File.size": ("u32 token", "u8 File::Result, u32 size", le("I", 1), 5, "Requires open file in this VM; use returned token."),
    "File.flush": ("u32 token", "u8 File::Result", le("I", 1), 1, "Requires open file in this VM; use returned token."),
    "File.close": ("u32 token", "u8 File::Result", le("I", 1), 1, "Use returned token; repeated close of successfully closed token is allowed."),
    "Filesystem.open": ("u8 File::Mode, relative path bytes (1..127, no NUL)", "u8 File::Result, u32 VM-owned token",
                        b"\x00example.bin", 5, "Scoped StorageRead (plus StorageWrite for writable modes); one active lease per Core, owned by one VM."),
    "Filesystem.create": ("u8 path length (1..127), relative path bytes, payload bytes", "u8 File::Result",
                          b"\x0bexample.binabc", 1,
                          "Scoped stream backend; StorageRead and StorageWrite permissions; CreateNew, fails if already exists."),
    "Filesystem.update": ("u8 path length (1..127), relative path bytes, payload bytes", "u8 File::Result",
                          b"\x0bexample.binxyz", 1,
                          "Scoped stream backend; StorageRead and StorageWrite permissions; Requires an explicitly safe replacement provider: preserve the existing file on reported failure. Stream-only backends return CAPABILITY_MISSING; no universal power-loss durability guarantee."),
    "Filesystem.read": ("1..127 relative path bytes, no NUL", "u8 File::Result, u32 byte count, then full payload on Ok",
                        b"example.bin", 32, "Scoped StorageRead. BufferTooSmall contains required size, no partial copy."),
    "Filesystem.get_size": ("1..127 relative path bytes, no NUL", "u8 File::Result, u32 size",
                            b"example.bin", 5, "Scoped StorageRead."),
    "ResourceManager.retrieve": ("u32 resource ID", "u32 ID, u8 Resource::Type, u32 size, raw payload",
                                 le("I", 0x10001), 32,
                                 "Whole bounded copy of Binary/Text only; NotFound if missing, no pointer-bearing descriptors."),
    "Network.is_connected": ("none", "u8 bool", b"", 1, "Network permission and actual association status required."),
    "Network.get_ip_address": ("none", "NUL-terminated IP string", b"", 64,
                               "Network permission and valid provider address required."),
    "Network.connect": ("SSID NUL password NUL (max. 33/65 bytes)", "none", b"fixture\0\0", 0,
                        "Network and Peripherals permissions; fixture SSID only, never actual credentials."),
    "Network.disconnect": ("none", "none", b"", 0, "Network and Peripherals permissions."),
    "Orientation.get": ("none", "u16 clockwise degrees", b"", 2, "Valid sensor-backed screen orientation required."),
    "Power.get_battery_percent": ("none", "u8 percent", b"", 1, "Valid provider battery estimate only."),
    "Power.is_charging": ("none", "u8 bool", b"", 1, "Valid provider charging status only."),
    "Power.is_external_power": ("none", "u8 bool", b"", 1, "Valid native source status only; browser is not supported."),
    "Random.get": ("none", "u32 value", b"", 4, "Deterministic OS-scoped generator, not cryptographic RNG."),
    "Random.seed": ("u32 seed", "none", le("I", 0x1234), 0, "Changes the OS-scoped deterministic generator; grant only under reviewed policy."),
    "System.get_version": ("none", "NUL-terminated version string", b"", 64, "Copied string; no borrowed pointer."),
    "Timer.millis": ("none", "u64 elapsed milliseconds", b"", 8, "Exact monotonic 64-bit platform provider required."),
    "Timer.micros": ("none", "u64 elapsed microseconds", b"", 8, "Exact monotonic 64-bit platform provider required."),
}


# Frozen provider routes are optional per target; NULL supplies virtual providers.
NATIVE.update({
    "Accelerometer.get": ("none","3 binary32 m/s²",b"",12,"Coherent device axes; Peripherals permission."),
    "Gyroscope.get": ("none","3 binary32 degrees/s",b"",12,"Coherent device axes; Peripherals permission."),
    "Audio.available": ("none","u32 stereo frames",b"",4,"44100 Hz stereo PCM16; Peripherals permission."),
    "Audio.write": ("interleaved i16 stereo frames","u32 accepted frames",le("hh",0,0),4,"Nonblocking; Peripherals permission."),
    "Audio.clear": ("none","none",b"",0,"Clear provider output; Peripherals permission."),
    "Camera.get_resolution_x": ("none","u32 pixels",b"",4,"Peripherals permission."),
    "Camera.get_resolution_y": ("none","u32 pixels",b"",4,"Peripherals permission."),
    "Camera.capture": ("none","complete RGB888 image",b"",MAX_OUTPUT,"Full frame must fit; Peripherals permission."),
    "Clock.get_time": ("none","3 u8 hour/minute/second",b"",3,"UTC only."),
    "Clock.get_date": ("none","u16 year, u8 month/day",b"",4,"UTC Gregorian."),
    "Clock.get": ("none","date (4 bytes), time (3 bytes)",b"",7,"Atomic UTC snapshot."),
    "Clock.set_time": ("3 u8 hour/minute/second","none",bytes([12,34,56]),0,"UTC; Peripherals permission."),
    "Clock.set_date": ("u16 year, u8 month/day","none",le("HBB",2026,12,25),0,"UTC; Peripherals permission."),
    "Clock.set": ("date (4 bytes), time (3 bytes)","none",le("HBBBBB",2026,12,25,12,34,56),0,"Atomic UTC; Peripherals permission."),
    "Clock.now": ("none","i64 Unix UTC seconds",b"",8,"Unavailable before Unix epoch."),
    "Console.available": ("none","u32 bytes",b"",4,"App-dedicated raw stream, Peripherals permission."),
    "Console.read": ("u32 maximum bytes","u32 count, bytes",le("I",4),8,"App-dedicated raw stream, Peripherals permission."),
    "Console.write": ("raw bytes","u32 accepted bytes",b"test",4,"App-dedicated raw stream, Peripherals permission."),
    "Filesystem.remove": ("relative path","u8 File::Result",b"example.bin",1,"Scoped StorageRead and StorageWrite."),
    "Filesystem.rename": ("u8 source length, source path, destination path","u8 File::Result",b"\x0bexample.binrenamed.bin",1,"Scoped StorageRead and StorageWrite."),
    "Filesystem.list": ("relative path or empty for app root","u8 File::Result; on Ok u16 count then dir u8, name length u8, name bytes repeated",b"",MAX_OUTPUT,"StorageRead; no partial listing on insufficient capacity."),
    "GPIO.set_mode": ("u32 pin, u8 mode","none",le("IB",1,1),0,"Peripherals permission; exact mode provider."),
    "GPIO.analog_read": ("u32 pin","u32 millivolts",le("I",1),4,"Peripherals permission."),
    "GPIO.digital_read": ("u32 pin","u8 level",le("I",1),1,"Peripherals permission."),
    "GPIO.digital_write": ("u32 pin, u8 level","none",le("IB",1,1),0,"Peripherals permission."),
    "Gamepad.get": ("none","u32 buttons, 4 i16 axes, 2 u16 triggers",b"",16,"Peripherals permission."),
    "Http.get": ("u32 timeout ms, URL bytes without NUL","u16 HTTP status, u32 body length, binary body",le("I",1)+b"http://127.0.0.1/",MAX_OUTPUT,"Network permission, native timeout 1..1000 ms. PVM clamps to its remaining whole-millisecond budget; no dispatch with less than 1 ms remaining. No implicit truncation."),
    "Keyboard.is_down": ("u16 HID usage","u8 bool",le("H",4),1,"App-dedicated input; Peripherals permission."),
    "Keyboard.read": ("none","u16 HID usage, u8 pressed",b"",3,"App-owned queue; NOT_FOUND when empty."),
    "LightSensor.get": ("none","binary32 lux",b"",4,"Peripherals permission."),
    "Memory.get_total": ("none","u64 bytes",b"",8,"Exact RAM domain from provider."),
    "Memory.get_free": ("none","u64 bytes",b"",8,"Exact RAM domain from provider."),
    "Microphone.available": ("none","u32 mono samples",b"",4,"App-dedicated raw 44100 Hz PCM16; Peripherals permission."),
    "Microphone.read": ("u32 maximum samples","u32 count; i16 mono samples",le("I",4),12,"App-dedicated raw 44100 Hz PCM16; Peripherals permission."),
    "Mouse.get": ("none","i32 x, i32 y, u8 buttons",b"",9,"Peripherals permission."),
    "Socket.open": ("u8 protocol (0 TCP, 1 UDP)","u32 VM token",bytes([0]),4,"Network permission; one live socket lease per VM."),
    "Socket.connect": ("u32 token, u16 port, numeric address bytes","u8 Socket::Result",le("IH",1,7)+b"127.0.0.1",1,"Use returned token, not illustrative sample."),
    "Socket.write": ("u32 token, bytes","u8 Socket::Result, u32 count",le("I",1)+b"test",5,"Use returned token; preserves one UDP datagram."),
    "Socket.read": ("u32 token, u32 maximum bytes","u8 Socket::Result, u32 count, bytes",le("II",1,4),9,"Use returned token."),
    "Socket.close": ("u32 token","none",le("I",1),0,"Close scoped token; VM cleanup also closes."),
    "Touch.get": ("u32 maximum contacts","u32 count, repeated u32 id, i32 x, i32 y",le("I",2),28,"Peripherals permission; stable provider contact IDs."),
    "Vibration.start": ("u8 strength, u32 milliseconds","none",le("BI",50,100),0,"Peripherals permission."),
    "Vibration.stop": ("none","none",b"",0,"Peripherals permission."),
})


def require(condition, message):
    if not condition:
        raise ValueError(message)


def symbols(name, method):
    cls = re.sub(r"([a-z0-9])([A-Z])", r"\1_\2", name).upper()
    return f"POCKETOS_CONTRACT_{cls}_{method.upper()}"


def load_operations():
    data = json.loads(MANIFEST.read_text())
    header = HEADER.read_text()
    ids = {name: int(value) for name, value in re.findall(r"\b(POCKETOS_CONTRACT_\w+)\s*=\s*(\d+)\b", header)}
    privileged_ids = set(re.findall(r"\bcase (POCKETOS_CONTRACT_\w+):", header))
    names = set()
    rows = []
    for contract in data["contracts"]:
        for route in contract["routes"]:
            for signature in route["signatures"]:
                method = signature.split("(", 1)[0].split()[-1].strip("*")
                name = contract["name"] + "." + method
                symbol = symbols(contract["name"], method)
                operation = len(rows) + 1
                require(name not in names and ids.get(symbol) == operation, f"operation ID drift: {name}")
                names.add(name)
                privileged = route["status"] == "privileged"
                require(privileged == (symbol in privileged_ids), f"privilege drift: {name}")
                if name in NATIVE:
                    require(not privileged, f"privileged native operation: {name}")
                    request, response, example, capacity, note = NATIVE[name]
                    disposition = "native bridge"
                else:
                    request = response = "not exposed"
                    example, capacity = b"", 0
                    disposition = "privileged" if privileged else "capability missing"
                    note = route["gap"]
                require(len(example) <= OUTPUT_ADDRESS and 0 <= capacity <= MAX_OUTPUT, f"example memory overflow: {name}")
                rows.append(dict(id=operation, name=name, signature=signature, disposition=disposition,
                                 request=request, response=response, example=example, capacity=capacity,
                                 note=note, privileged=privileged, symbol=symbol))
    require(len(rows) == ids.get("POCKETOS_CONTRACT_OPERATION_COUNT") == 87, "expected exactly 87 IDs")
    require(set(NATIVE) <= names, "unknown native operation")
    require(set(ids) == {row["symbol"] for row in rows} | {"POCKETOS_CONTRACT_INVALID", "POCKETOS_CONTRACT_OPERATION_COUNT"},
            "extra operation enum entries")
    return rows


def package(row):
    # U32_CONST writes padded input words. Actual input length is not padded.
    # Update, Event and Exit point to the shared HALT, never repeat commands.
    example = row["example"]
    code = bytearray()
    padded = example + bytes((-len(example)) % 4)
    for offset in range(0, len(padded), 4):
        code += b"\x09" + le("H", INPUT_ADDRESS + offset) + padded[offset:offset + 4]
    code += b"\x13" + le("6H", row["id"], INPUT_ADDRESS, len(example), OUTPUT_ADDRESS,
                           row["capacity"], RESULT_ADDRESS)
    halt = len(code)
    code.append(0)
    require(len(code) <= 752, f"code overflow: {row['name']}")
    return b"PVM1" + le("6H", MEMORY_BYTES, len(code), 0, halt, halt, halt) + code


def render_docs(rows):
    n = sum(row["disposition"] == "native bridge" for row in rows)
    p = sum(row["privileged"] for row in rows)
    lines = ["# PVM1 Contract-call operation reference", "",
             "Generated by [tools/pvm_contract_examples.py](../tools/pvm_contract_examples.py); do not edit by hand.", "",
             f"All **{len(rows)}** frozen callable declarations have stable IDs. {n} have a native bridge, "
             f"{len(rows)-n-p} return explicit capability missing, and {p} are privileged. A native bridge is not a guarantee of hardware availability or authorization.", "",
             "Each row preserves the pinned C++ signature from the [canonical inventory](CONTRACT_COVERAGE.md). "
             "No constructors, destructors, raw pointers or Store metadata receive IDs. "
             "The wire protocol is little-endian except where a Contract explicitly specifies a byte order. "
             "Native booleans are encoded as a single byte (0 or 1). The VM returns ABI status and actual output length in a separate result record. "
             "Never interpret zeroed output after failure as a successful read. Unavailable and privileged IDs intentionally have no data wire contract yet; their call examples use empty spans and exercise the status path.", "",
             "## Run and inspect the examples", "",
             "```sh", "# Generate the complete runnable package for one operation.",
             "python3 tools/pvm_contract_examples.py --operation Timer.millis --output /tmp/timer.pvm",
             "# Print available IDs, example input bytes and output capacity.",
             "python3 tools/pvm_contract_examples.py --list",
             "# Run the generated 87-package test suite through FAST.", "sh build.sh fast", "```", "",
             "Each standalone example has 512 bytes of linear memory: input at offset 0, output at offset 128, result at offset 504. "
             "Init writes the sample input using U32_CONST, calls the operation exactly once, then halts; Update/Event/Exit only halt. "
             "Inspect signed i32 status at 504 and u32 count at 508 first. The fixture executes the exact generated packages against an explicitly unavailable test provider and a trusted allowlist. It verifies dispatch, input bytes, output capacity, deny-by-default and hard denial of privileged IDs. "
             "It does not emulate working hardware, and does not authorize applying mutating operations on devices. A second real Core/ABI fixture runs all unavailable and privileged package examples and checks the corresponding native ABI results.", "",
             "A production trusted host must allow only selected operation IDs; the native bridge independently validates arguments, limits and provider readiness. See [instruction encoding](VM_INSTRUCTIONS.md), [native runtime](VM_RUNTIME.md) and [call examples](CONTRACT_EXAMPLES.md).", "",
             "Filesystem results have two levels: ABI status first, then (only when ABI status is OK) the frozen File::Result byte: "
             "0 Ok, 1 NotFound, 2 AlreadyExists, 3 NoSpace, 4 BufferTooSmall, 5 InvalidArgument, 6 AccessDenied, 7 NotSupported, 8 IoError. "
             "Filesystem open and whole-file InvalidArgument/AccessDenied/NotSupported map to ABI errors and do not produce a File::Result byte. On an authorized live File token, File methods preserve the backend result and partial transfer counts; invalid token/transport errors are ABI errors. "
             "For other results, ABI OK means the result record is valid, not that the requested filesystem operation succeeded. "
             "Use U8_GET to extract File::Result, then a raw unaligned u32 memory operation for the token/count at output offset +1. "
             "File::Mode is 0 Read, 1 ReadWrite, 2 CreateNew, 3 Truncate. Whole-file calls own and close scoped native handles synchronously. An open file token is owned by a single VM lifecycle; it is not a native pointer. "
             "File operation samples encode illustrative token 1 and do not manufacture a valid handle: in a real app request Filesystem.open first, check both statuses, "
             "then use its returned token. Keep file operations within the owning VM; another VM may not run until the lease is released. Explicit close failures leave the file open for retry. Direct ABI invocation without that lifecycle scope cannot operate on File handles.", "",
             "## Operation IDs", "",
             "| ID | Frozen declaration | Route | Input | Output | Example bytes / capacity | Provider constraints / gap |",
             "| ---: | --- | --- | --- | --- | --- | --- |"]
    for row in rows:
        signature = row["signature"]
        sample = row["example"].hex(" ") or "—"
        cols = [str(row["id"]), f"{row['name'].split('.')[0]}: `{signature}`", row["disposition"], row["request"], row["response"],
                f"`{sample}` / {row['capacity']} B", row["note"]]
        lines.append("| " + " | ".join(c.replace("|", "\\|") for c in cols) + " |")
    return "\n".join(lines) + "\n"


def render_fixture(rows):
    lines = ["// Generated by tools/pvm_contract_examples.py. Do not edit by hand.", ""]
    for row in rows:
        def array(b):
            return ", ".join(f"0x{x:02x}" for x in b or b"\x00")
        lines.append(f"static constexpr uint8_t input_{row['id']}[] = {{{array(row['example'])}}};")
        lines.append(f"static constexpr uint8_t package_{row['id']}[] = {{{array(package(row))}}};")
    lines += ["", "static constexpr Example examples[] = {"]
    for row in rows:
        i = row["id"]
        lines.append(f"    {{{row['symbol']}, \"{row['name']}\", input_{i}, {len(row['example'])}, {row['capacity']}, package_{i}, sizeof(package_{i}), {str(row['privileged']).lower()}, {str(row['disposition'] == 'native bridge').lower()}}},")
    return "\n".join(lines + ["};", ""])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--check", action="store_true", help="verify generated reference and fixtures")
    mode.add_argument("--list", action="store_true", help="list all operations and example input/capacity")
    mode.add_argument("--operation", help="emit package for Contract.method or numeric ID")
    parser.add_argument("--output", type=Path, help="write selected standalone package")
    args = parser.parse_args()
    try:
        rows = load_operations()
        if args.operation:
            require(args.output, "--operation requires --output")
            selected = [r for r in rows if args.operation in (r['name'], str(r['id']))]
            require(len(selected) == 1, f"unknown operation: {args.operation}")
            args.output.write_bytes(package(selected[0]))
            print(f"wrote {args.output} ({selected[0]['name']})")
        elif args.list:
            require(not args.output, "--output requires --operation")
            for row in rows:
                print(f"{row['id']:02} {row['name']:<28} {row['disposition']:<18} {row['example'].hex() or '-'} / {row['capacity']}")
        else:
            require(not args.output, "--output requires --operation")
            for path, content in ((DOC, render_docs(rows)), (FIXTURE, render_fixture(rows))):
                if args.check:
                    require(path.read_text() == content, f"stale generated file: {path.relative_to(ROOT)}")
                else:
                    path.write_text(content)
            print(f"PVM1 Contract examples: PASS ({len(rows)} generated packages)")
    except (ValueError, KeyError, OSError) as exc:
        print(f"PVM1 Contract examples: FAIL: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
