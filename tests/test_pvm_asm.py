#!/usr/bin/env python3
"""Check all PVM1 mnemonics against manually specified wire bytes."""
from pathlib import Path
import struct
import sys
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from pvm_asm import assemble  # noqa: E402


def program(body, memory=512):
    return f".memory {memory}\n.entry init code\n.entry update code\n.entry event code\n.entry exit code\ncode:\n{body}\n"


class AssemblerTest(unittest.TestCase):
    def test_wire_encodings(self):
        cases = {
            "HALT": "00",
            "CLEAR 0x1234": "01 34 12",
            'TEXT -1 2 1 0x1234 "Hi #!"': "02 ff ff 02 00 01 34 12 05 48 69 20 23 21",
            "EVENT_X 6": "03 06 00",
            "REG_GET 12 AUDIO volume": "04 0c 00 05 06 41 55 44 49 4f 76 6f 6c 75 6d 65",
            "REG_SET 12 AUDIO volume": "05 0c 00 05 06 41 55 44 49 4f 76 6f 6c 75 6d 65",
            "VALUE_CONST 12 empty": "06 0c 00 00",
            "VALUE_CONST 12 bool true": "06 0c 00 01 01 00 00 00",
            "VALUE_CONST 12 int -3": "06 0c 00 02 fd ff ff ff",
            "VALUE_CONST 12 float 1.5": "06 0c 00 03 00 00 c0 3f",
            'VALUE_CONST 12 string "ab"': "06 0c 00 04 02 61 62",
            "SYS_GET 8 width": "07 08 00 03",
            "INVALIDATE": "08",
            "U32_CONST 12 0x12345678": "09 0c 00 78 56 34 12",
            "ADD_U32 4 8 12": "0a 04 00 08 00 0c 00",
            "SUB_U32 4 8 12": "0b 04 00 08 00 0c 00",
            "JUMP code": "0c 00 00",
            "JZ 4 code": "0d 04 00 00 00",
            "PIXEL -2 3 0x5678": "0e fe ff 03 00 78 56",
            "LINE -1 2 3 -4 0x5678": "0f ff ff 02 00 03 00 fc ff 78 56",
            "RECT 1 2 5 6 0xabcd 1 2": "10 01 00 02 00 05 00 06 00 cd ab 01 02 00",
            "CIRCLE 1 2 3 0xabcd 1": "11 01 00 02 00 03 00 cd ab 01",
            "SYS_TIME64 8 micros": "12 08 00 01",
            "CONTRACT_CALL Timer.millis 0 0 128 8 504": "13 53 00 00 00 00 00 80 00 08 00 f8 01",
            "U8_GET 4 8": "14 04 00 08 00",
            "EVENT_GET 12 duration_ms": "15 0c 00 05",
        }
        for mnemonic, wire in cases.items():
            with self.subTest(mnemonic=mnemonic):
                expected = bytes.fromhex(wire + " 00")
                self.assertEqual(assemble(program(mnemonic + "\nHALT")), b"PVM1" +
                                 struct.pack("<6H", 512, len(expected), 0, 0, 0, 0) + expected)

    def test_labels_and_lifecycle(self):
        source = """
.memory 4
.entry init init
.entry update tick
.entry event end
.entry exit end
init: JUMP end
tick: JZ 0 init
end: HALT
"""
        self.assertEqual(assemble(source), bytes.fromhex(
            "50 56 4d 31 04 00 09 00 00 00 03 00 08 00 08 00 0c 08 00 0d 00 00 00 00 00"))

    def test_reject_invalid_assembly(self):
        cases = ["JUMP nowhere", "U32_CONST 509 1", "EVENT_GET 0 6", "RECT 0 0 10 10 0 1 6",
                 "REG_GET 0 SERVICE99 key", "VALUE_CONST 0 float nan", "VALUE_CONST 0 bool 2",
                 "TEXT 0 0 3 0 t", "CONTRACT_CALL 88 0 0 0 4 4",
                 "CONTRACT_CALL 83 0 8 4 8 16", "CONTRACT_CALL 83 0 0 128 8 508",
                 "HALT extra", "NOT_REAL", "code: HALT"]
        for body in cases:
            with self.subTest(body=body), self.assertRaises(ValueError):
                assemble(program(body + "\nHALT"))
        with self.assertRaises(ValueError):
            assemble(program("CLEAR 1"))
        with self.assertRaises(ValueError):
            assemble(program("U32_CONST 0 0\n" * 108 + "HALT"))

    def test_examples_are_reproducible(self):
        for name in ("button", "graphics_button"):
            source = (ROOT / "examples/pvm" / (name + ".pvmasm")).read_text()
            package = assemble(source)
            self.assertEqual(package[:4], b"PVM1")
            self.assertLessEqual(len(package), 768)
            self.assertEqual(package, assemble(source))


if __name__ == "__main__":
    unittest.main()
