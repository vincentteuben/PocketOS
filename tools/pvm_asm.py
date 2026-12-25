#!/usr/bin/env python3
"""Tiny, dependency-free PVM1 assembler. See doc/PVM_QUICKSTART.md."""
import argparse
import math
from pathlib import Path
import re
import shlex
import struct

from pvm_contract_examples import load_operations


# Fixed-width operands and their memory spans. The interpreter independently
# validates the complete binary when loading it.
FIXED = {
    "HALT": (0x00, "", ()),
    "CLEAR": (0x01, "H", ()),
    "EVENT_X": (0x03, "H", ((0, 2),)),
    "SYS_GET": (0x07, "HB", ((0, 4),)),
    "INVALIDATE": (0x08, "", ()),
    "U32_CONST": (0x09, "HI", ((0, 4),)),
    "ADD_U32": (0x0A, "HHH", ((0, 4), (1, 4), (2, 4))),
    "SUB_U32": (0x0B, "HHH", ((0, 4), (1, 4), (2, 4))),
    "JUMP": (0x0C, "H", ()),
    "JZ": (0x0D, "HH", ((0, 4),)),
    "PIXEL": (0x0E, "hhH", ()),
    "LINE": (0x0F, "hhhhH", ()),
    "RECT": (0x10, "hhHHHBH", ()),
    "CIRCLE": (0x11, "hhHHB", ()),
    "SYS_TIME64": (0x12, "HB", ((0, 8),)),
    "U8_GET": (0x14, "HH", ((0, 4), (1, 1))),
    "EVENT_GET": (0x15, "HB", ((0, 4),)),
}
ENTRY_NAMES = ("init", "update", "event", "exit")
SELECTORS = {
    "SYS_GET": {"capabilities": 0, "millis": 1, "micros": 2, "width": 3, "height": 4},
    "SYS_TIME64": {"millis": 0, "micros": 1},
    "EVENT_GET": {"type": 0, "x": 1, "y": 2, "dx": 3, "dy": 4, "duration_ms": 5},
}


def require(condition, message):
    if not condition:
        raise ValueError(message)


def number(token):
    return int(token, 10) if re.fullmatch(r"[+-]?[0-9]+", token) else int(token, 0)


def pack(fmt, *values):
    try:
        return struct.pack("<" + fmt, *values)
    except (struct.error, OverflowError) as error:
        raise ValueError(f"operand out of range: {error}") from error


def counted(token, minimum, maximum, nonzero=False):
    data = token.encode("utf-8")
    require(minimum <= len(data) <= maximum, f"string must contain {minimum}..{maximum} UTF-8 bytes")
    require(not nonzero or bytes([0]) not in data, "embedded NUL")
    return data


def span(memory, address, size):
    require(0 <= address <= memory and 0 <= size <= memory - address, "VM memory span out of bounds")


def overlap(a, b):
    return a[1] and b[1] and a[0] < b[0] + b[1] and b[0] < a[0] + a[1]


def encode(name, args, memory, operations, labels=None):
    def arity(n):
        require(len(args) == n, f"{name} expects {n} operands")

    def target(token):
        # Pass one reserves instruction length; pass two resolves labels.
        if labels is None:
            return 0
        require(token in labels, f"unknown jump label: {token}")
        return labels[token]

    if name in FIXED:
        opcode, fmt, spans = FIXED[name]
        arity(len(fmt))
        values = []
        for index, token in enumerate(args):
            if name in ("JUMP", "JZ") and index == len(args) - 1:
                value = target(token)
            elif name in SELECTORS and index == 1:
                choices = SELECTORS[name]
                value = choices[token] if token in choices else number(token)
                require(value in choices.values(), f"unknown {name} selector: {token}")
            else:
                value = number(token)
            values.append(value)
        for index, size in spans:
            span(memory, values[index], size)
        if name in ("PIXEL", "LINE", "RECT", "CIRCLE"):
            coordinates = values[:4 if name == "LINE" else 2]
            require(all(-4096 <= n <= 4096 for n in coordinates), "draw coordinate out of range")
        if name == "RECT":
            _, _, width, height, _, filled, radius = values
            require(1 <= width <= 4096 and 1 <= height <= 4096 and filled in (0, 1)
                    and 0 <= radius <= min(width, height) // 2, "invalid rectangle")
        if name == "CIRCLE":
            require(0 <= values[2] <= 4096 and values[4] in (0, 1), "invalid circle")
        return bytes([opcode]) + pack(fmt, *values)

    if name == "TEXT":
        arity(5)
        x, y, size, color = map(number, args[:4])
        require(size in (0, 1, 2), "TEXT size must be 0, 1 or 2")
        data = counted(args[4], 0, 255)
        return bytes([2]) + pack("hhBHB", x, y, size, color, len(data)) + data

    if name in ("REG_GET", "REG_SET"):
        arity(3)
        address = number(args[0])
        span(memory, address, 44)
        service = counted(args[1], 1, 8, True)
        key = counted(args[2], 1, 39, True)
        return bytes([4 if name == "REG_GET" else 5]) + pack("HBB", address, len(service), len(key)) + service + key

    if name == "VALUE_CONST":
        require(len(args) >= 2, "VALUE_CONST expects address and type")
        address, kind = number(args[0]), args[1].lower()
        span(memory, address, 44)
        kinds = ("empty", "bool", "int", "float", "string")
        require(kind in kinds, "unknown value type")
        arity(2 if kind == "empty" else 3)
        data = b""
        if kind == "bool":
            value = {"true": 1, "false": 0}.get(args[2].lower())
            if value is None:
                value = number(args[2])
            require(value in (0, 1), "boolean must be true/false or 0/1")
            data = pack("I", value)
        elif kind == "int":
            data = pack("i", number(args[2]))
        elif kind == "float":
            value = float(args[2])
            require(math.isfinite(value), "non-finite float")
            data = pack("f", value)
            require(math.isfinite(struct.unpack("<f", data)[0]), "non-finite binary32")
        elif kind == "string":
            value = counted(args[2], 0, 39, True)
            data = bytes([len(value)]) + value
        return bytes([6]) + pack("HB", address, kinds.index(kind)) + data

    if name == "CONTRACT_CALL":
        arity(6)
        op = operations[args[0]] if args[0] in operations else number(args[0])
        require(op in operations.values(), "unknown Contract ID")
        src, length, dst, capacity, result = map(number, args[1:])
        spans = ((src, length), (dst, capacity), (result, 8))
        for address, size in spans:
            span(memory, address, size)
        require(not any(overlap(a, b) for i, a in enumerate(spans) for b in spans[i + 1:]),
                "Contract input/output/result overlap")
        return bytes([0x13]) + pack("6H", op, src, length, dst, capacity, result)
    raise ValueError(f"unknown mnemonic: {name}")


def assemble(source):
    """Return the complete 16-byte PVM1 header plus assembled code."""
    operations = {row["name"]: row["id"] for row in load_operations()}
    memory = None
    entries = {}
    labels = {}
    instructions = []
    pc = 0
    for line_number, line in enumerate(source.splitlines(), 1):
        try:
            tokens = shlex.split(line, comments=True, posix=True)
            if not tokens:
                continue
            if tokens[0] == ".memory":
                require(memory is None and not instructions and len(tokens) == 2, "declare .memory once before code")
                memory = number(tokens[1])
                require(0 <= memory <= 512, "memory must be 0..512 bytes")
                continue
            if tokens[0] == ".entry":
                require(len(tokens) == 3 and tokens[1] in ENTRY_NAMES, "use .entry init|update|event|exit label")
                require(tokens[1] not in entries, "duplicate lifecycle entry")
                entries[tokens[1]] = tokens[2]
                continue
            if tokens[0].endswith(":"):
                label = tokens.pop(0)[:-1]
                require(re.fullmatch(r"[A-Za-z_][A-Za-z_0-9]*", label) is not None, "invalid label")
                require(label not in labels, f"duplicate label: {label}")
                labels[label] = pc
                if not tokens:
                    continue
            require(memory is not None, "declare .memory before instructions")
            name, args = tokens[0].upper(), tokens[1:]
            body = encode(name, args, memory, operations)
            instructions.append((line_number, pc, name, args))
            pc += len(body)
            require(pc <= 752, "code exceeds 752 bytes")
        except ValueError as error:
            raise ValueError(f"line {line_number}: {error}") from error
    require(memory is not None and instructions, "missing memory or code")
    require(set(entries) == set(ENTRY_NAMES), "declare all four lifecycle entries")
    require(all(label in labels and labels[label] < pc for label in entries.values()), "unknown or empty entry label")
    require(all(offset < pc for offset in labels.values()), "label after last instruction")
    require(instructions[-1][2] in ("HALT", "JUMP"), "last instruction must be HALT or JUMP")
    code = bytearray()
    for line_number, offset, name, args in instructions:
        try:
            require(len(code) == offset, "internal assembler layout error")
            code.extend(encode(name, args, memory, operations, labels))
        except ValueError as error:
            raise ValueError(f"line {line_number}: {error}") from error
    return b"PVM1" + pack("6H", memory, len(code), *(labels[entries[name]] for name in ENTRY_NAMES)) + code


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("-o", "--output", type=Path, required=True)
    args = parser.parse_args()
    try:
        package = assemble(args.source.read_text(encoding="utf-8"))
        args.output.write_bytes(package)
    except (OSError, ValueError) as error:
        parser.exit(1, f"pvm_asm: {error}\n")
    print(f"PVM1: {len(package)} bytes -> {args.output}")


if __name__ == "__main__":
    main()
