"""Lossless vector views of PocketOS's native 1bpp icons and theme defaults."""
from pathlib import Path
import re

ICON_SIZE = 32


def _enum_names(text, name, sentinel):
    match = re.search(r"\benum(?:\s+class)?\s+" + name + r"\s*:[^{]+\{([^}]+)\}", text)
    if not match:
        raise ValueError(f"{name} enum not found")
    names = [entry.strip() for entry in match.group(1).split(",") if entry.strip()]
    if not names or names[-1] != sentinel or any(not re.fullmatch(r"[A-Za-z_]\w*", entry)
                                                  for entry in names):
        raise ValueError(f"{name} enum changed; review its stable resource order")
    if len(set(names)) != len(names):
        raise ValueError(f"duplicate {name} members")
    return names[:-1]


def _validate_mask(rows):
    if len(rows) != ICON_SIZE or any(not re.fullmatch(r"[.#]{32}", row) for row in rows):
        raise ValueError("native icon must contain exactly 32 rows of 32 . or # pixels")


def read_masks(root: Path):
    enum = (root / "src/pocketos/resource.h").read_text(encoding="utf-8")
    names = _enum_names(enum, "PocketOSIcon", "Count")
    source = (root / "src/resources/icons/icons_32x32_1bpp.h").read_text(encoding="utf-8")
    block = re.search(r"\bICON_SOURCE\[ICON_COUNT\]\[32\]\[33\]\s*=\s*\{(.*?)^\};",
                      source, re.S | re.M)
    if not block:
        raise ValueError("1bpp icon source table not found")
    entries = re.findall(r"\{\s*//\s*([A-Za-z_]\w*)\s*\n([^}]+)\},", block.group(1))
    # Do not silently drop renamed/missing/extra icon groups.
    if [name for name, _ in entries] != names:
        raise ValueError("1bpp source comments no longer match PocketOSIcon enum order")
    result = []
    for name, data in entries:
        rows = tuple(re.findall(r'"([.#]*)"\s*,', data))
        _validate_mask(rows)
        if re.sub(r'"[.#]*"\s*,\s*', "", data).strip():
            raise ValueError(f"unexpected 1bpp source syntax for {name}")
        result.append((name, rows))
    return result


def mask_to_path(rows):
    """Cover exactly the set pixels with closed integer-grid SVG rectangles.

    Merge identical runs on consecutive rows; this keeps the compound path
    small without changing a pixel or inventing smoothed contours.
    """
    _validate_mask(rows)
    active = {}
    rectangles = []
    for y, row in enumerate((*rows, "." * ICON_SIZE)):
        runs = {(run.start(), run.end()) for run in re.finditer(r"#+", row)}
        for run in sorted(active.keys() - runs):
            rectangles.append((*run, active.pop(run), y))
        for run in sorted(runs - active.keys()):
            active[run] = y
    return " ".join(f"M{x0} {y0} H{x1} V{y1} H{x0} Z"
                    for x0, x1, y0, y1 in sorted(rectangles, key=lambda r: (r[2], r[0], r[3], r[1])))


def path_to_mask(path):
    """Inverse of the exact rectangular path format; reject arbitrary geometry.

    This is deliberately not a generic SVG rasterizer. Curves, transforms,
    fractional pixels, overlaps, or path commands that aren't generated above
    need separate approval/rasterization rather than a silent conversion.
    """
    remaining = path.strip()
    rows = [["."] * ICON_SIZE for _ in range(ICON_SIZE)]
    rectangle = re.compile(r"M\s*(\d+)\s+(\d+)\s+H\s*(\d+)\s+V\s*(\d+)\s+H\s*(\d+)\s+Z(?:\s+|$)")
    while remaining:
        match = rectangle.match(remaining)
        if not match:
            raise ValueError("mask path is not a sequence of integer pixel rectangles")
        x0, y0, x1, y1, end_x = map(int, match.groups())
        if not (x0 == end_x and 0 <= x0 < x1 <= ICON_SIZE and 0 <= y0 < y1 <= ICON_SIZE):
            raise ValueError("mask rectangle is malformed or outside the 32×32 grid")
        for y in range(y0, y1):
            for x in range(x0, x1):
                if rows[y][x] == "#":
                    raise ValueError("overlapping mask rectangles")
                rows[y][x] = "#"
        remaining = remaining[match.end():]
    return tuple("".join(row) for row in rows)


def icon_sections(root: Path):
    entries = [(f"mask-{name}", name, ICON_SIZE, ICON_SIZE,
                f'<path fill="#000000" d="{mask_to_path(rows)}"/>')
               for name, rows in read_masks(root)]
    return [("Native 1bpp icon masks (32×32)", entries)]


def rgb565(r, g, b):
    """The same channel truncation used by PocketOS's rgb565 helper."""
    if any(not isinstance(channel, int) or not 0 <= channel <= 255 for channel in (r, g, b)):
        raise ValueError("RGB channels must be integers in 0..255")
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


def rgb565_hex(color):
    """Expand actual 565 bits using the same conversion as the THEME picker."""
    if not isinstance(color, int) or not 0 <= color <= 0xFFFF:
        raise ValueError("RGB565 color must be a 16-bit integer")
    r, g, b = ((color >> 11) & 31), ((color >> 5) & 63), color & 31
    return f"#{r * 255 // 31:02X}{g * 255 // 63:02X}{b * 255 // 31:02X}"


def hex_to_rgb565(color):
    """Quantize a solid six-digit SVG swatch color back to a runtime color."""
    if not re.fullmatch(r"#[0-9A-Fa-f]{6}", color):
        raise ValueError("palette swatch must use a six-digit RGB color")
    return rgb565(*(int(color[i:i+2], 16) for i in (1, 3, 5)))


def read_palettes(root: Path):
    source = (root / "src/pocketos/internal.h").read_text(encoding="utf-8")
    names = _enum_names(source, "ThemeSlot", "ThemeSlotCount")
    names = [name.removeprefix("Theme") for name in names]
    palettes = []
    for mode in ("light", "dark"):
        pattern = rf"\bpocketos::Theme\s+{mode}\s*=\s*\{{\s*\{{(.*?)\}}\s*\}}\s*;"
        table = re.search(pattern, source, re.S)
        if not table:
            raise ValueError(f"default {mode} theme palette not found")
        rgb = r"pocketos::rgb565\(\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*\)"
        colors = re.findall(rgb, table.group(1))
        if len(colors) != len(names) or re.sub(rgb, "", table.group(1)).strip(" \t\r\n,"):
            raise ValueError(f"default {mode} theme colors do not match theme slots")
        palettes.append((mode.upper(), [(slot, rgb565(*(int(c) for c in value)))
                                        for slot, value in zip(names, colors)]))
    return palettes


def palette_sections(root: Path):
    sections = []
    for mode, colors in read_palettes(root):
        entries = []
        for slot, color in colors:
            hex_color = rgb565_hex(color)
            # A hairline outline makes the white swatch visible on the sheet.
            # It is decorative; only the solid fill is the theme resource.
            label = f"{slot} / {hex_color} / 0x{color:04X}"
            entries.append((f"palette-{mode}-{slot}", label, 32, 24,
                            f'<path fill="{hex_color}" stroke="#8A929A" stroke-width="0.5" '
                            'd="M0 0 H32 V24 H0 Z"/>'))
        sections.append((f"{mode.title()} theme palette (RGB565 defaults)", entries))
    return sections
