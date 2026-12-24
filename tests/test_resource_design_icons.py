"""Lossless and independently checkable native icon and theme vector exports."""
from pathlib import Path
import re
import sys
import unittest
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from resource_design_icons import (
    hex_to_rgb565, icon_sections, mask_to_path, palette_sections, path_to_mask,
    read_masks, read_palettes, rgb565, rgb565_hex,
)


def rasterize_at_centers(path):
    """Independent sample of rectangle geometry at native pixel centers."""
    parts = [tuple(map(int, coords))
             for coords in re.findall(r"M(\d+) (\d+) H(\d+) V(\d+) H(\d+) Z", path)]
    assert len(parts) == path.count("M")
    return tuple("".join(
        "#" if any(a <= x + 0.5 < b and top <= y + 0.5 < bottom
                   for a, top, b, bottom, _ in parts) else "."
        for x in range(32)) for y in range(32))


class NativeIcons(unittest.TestCase):
    def test_exact_hand_authored_fixture(self):
        rows = [".###............................", ".###............................",
                ".....##........................."] + ["." * 32] * 29
        expected = "M1 0 H4 V2 H1 Z M5 2 H7 V3 H5 Z"
        self.assertEqual(mask_to_path(rows), expected)
        self.assertEqual(path_to_mask(expected), tuple(rows))
        self.assertEqual(rasterize_at_centers(expected), tuple(rows))

    def test_every_native_icon_matches_original_mask(self):
        icons = read_masks(ROOT)
        sections = icon_sections(ROOT)
        self.assertEqual(len(sections), 1)
        entries = sections[0][1]
        self.assertEqual(len(entries), len(icons))
        self.assertGreaterEqual(len(entries), 19)
        self.assertEqual(len(set(identifier for identifier, *_ in entries)), len(entries))
        self.assertIn("mask-DateTime", [entry[0] for entry in entries])
        self.assertIn("mask-Network", [entry[0] for entry in entries])

        # Independent extraction of all native 32-character source rows.
        source = (ROOT / "src/resources/icons/icons_32x32_1bpp.h").read_text()
        source_rows = re.findall(r'^\s*"([.#]{32})",\s*$', source, flags=re.M)
        self.assertEqual(len(source_rows), len(entries) * 32)
        for i, (identifier, name, width, height, markup) in enumerate(entries):
            with self.subTest(icon=identifier):
                self.assertEqual(identifier, f"mask-{name}")
                self.assertEqual((width, height), (32, 32))
                path = ET.fromstring(markup)
                self.assertEqual(path.tag, "path")
                self.assertEqual(path.get("fill"), "#000000")
                expected = tuple(source_rows[i * 32:(i+1) * 32])
                self.assertEqual(path_to_mask(path.get("d")), expected)
                self.assertEqual(rasterize_at_centers(path.get("d")), expected)

    def test_boundary_and_empty_bitmap(self):
        rows = ["#" * 32] + ["#" + "." * 30 + "#"] * 30 + ["#" * 32]
        self.assertEqual(path_to_mask(mask_to_path(rows)), tuple(rows))
        self.assertEqual(rasterize_at_centers(mask_to_path(rows)), tuple(rows))
        empty = tuple("." * 32 for _ in range(32))
        self.assertEqual(mask_to_path(empty), "")
        self.assertEqual(path_to_mask(""), empty)

    def test_invalid_mask_geometry_rejected(self):
        for path in ("M0 0 H33 V1 H0 Z", "M0 0 H1 V0 H0 Z", "M0 0 H2 V1 H1 Z",
                     "M0 0 H2 V2 H0 Z M1 1 H3 V2 H1 Z", "M1.5 0 H2 V1 H0 Z",
                     "M1 0 C2 2 3 3 4 4 Z", "M0 0 H1 V1 H0 Z trailing"):
            with self.subTest(path=path), self.assertRaises(ValueError):
                path_to_mask(path)
        with self.assertRaises(ValueError):
            mask_to_path(["." * 32])
        with self.assertRaises(ValueError):
            mask_to_path(["*" * 32] * 32)


class ThemePalette(unittest.TestCase):
    def test_runtime_conversion_known_values(self):
        # Known input from current default colors, and primary color boundaries.
        vectors = [((255, 255, 255), 0xFFFF, "#FFFFFF"),
                   ((0, 0, 0), 0x0000, "#000000"),
                   ((20, 101, 172), 0x1335, "#1065AC"),
                   ((43, 148, 235), 0x2CBD, "#2995EE"),
                   ((0, 22, 40), 0x00A5, "#001429"),
                   ((255, 0, 0), 0xF800, "#FF0000"),
                   ((0, 255, 0), 0x07E0, "#00FF00"),
                   ((0, 0, 255), 0x001F, "#0000FF")]
        for channels, encoded, hex_color in vectors:
            with self.subTest(channels=channels):
                self.assertEqual(rgb565(*channels), encoded)
                self.assertEqual(rgb565_hex(encoded), hex_color)
                self.assertEqual(hex_to_rgb565(hex_color), encoded)

    def test_all_65536_swatches_are_losslessly_roundtrippable(self):
        for encoded in range(65536):
            self.assertEqual(hex_to_rgb565(rgb565_hex(encoded)), encoded)

    def test_palette_sections_have_native_order_and_exact_color(self):
        palettes = read_palettes(ROOT)
        sections = palette_sections(ROOT)
        self.assertEqual([mode for mode, _ in palettes], ["LIGHT", "DARK"])
        self.assertEqual(len(sections), 2)
        expected_slots = ["BackgroundLow", "BackgroundHigh", "StandardLow",
                          "StandardHigh", "AccentLow", "AccentHigh"]
        source = (ROOT / "src/pocketos/internal.h").read_text()
        for (mode, slots), (_, entries) in zip(palettes, sections):
            self.assertEqual([name for name, _ in slots], expected_slots)
            self.assertEqual(len(entries), 6)
            # Independent read and quantization from actual mode initializer.
            row = re.search(rf"pocketos::Theme\s+{mode.lower()}\s*=([^;]+);", source).group(1)
            triples = re.findall(r"rgb565\(\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*\)", row)
            self.assertEqual(len(triples), 6)
            for (slot, runtime), (identifier, label, width, height, markup), triple in zip(slots, entries, triples):
                with self.subTest(mode=mode, slot=slot):
                    r, g, b = map(int, triple)
                    self.assertEqual(runtime, (r // 8) * 2048 + (g // 4) * 32 + b // 8)
                    self.assertEqual(identifier, f"palette-{mode}-{slot}")
                    self.assertEqual((width, height), (32, 24))
                    swatch = ET.fromstring(markup)
                    self.assertEqual(hex_to_rgb565(swatch.get("fill")), runtime)
                    self.assertIn(swatch.get("fill"), label)
                    self.assertIn(f"0x{runtime:04X}", label)

    def test_invalid_palette_colors_rejected(self):
        for color in ("#abc", "#ABCDEF00", "none", "#ZZ0000"):
            with self.assertRaises(ValueError):
                hex_to_rgb565(color)
        for value in (0x10000, -1):
            with self.assertRaises(ValueError):
                rgb565_hex(value)
        with self.assertRaises(ValueError):
            rgb565(255, -1, 0)


if __name__ == "__main__":
    unittest.main()
