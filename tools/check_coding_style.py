#!/usr/bin/env python3
"""Check or apply the PocketOS Vincent coding style (clang-format 18.1.8)."""
import argparse
from pathlib import Path
import re
import subprocess
import sys

from review_spacing import add_review_spacing

ROOT = Path(__file__).resolve().parents[1]
VERSION = "18.1.8"
# Independent upstream contracts/engines and derived assets must stay intact.
PRESERVE = (
    "src/pocketos/contracts/", "src/graphics/rasta/", "src/graphics/kehmra/",
    "src/graphics/fenix/", "src/apps/groveguard/assets/", "src/resources/audio/",
    "src/resources/fonts/", "src/resources/images/", "src/apps/app_store/catalog_snapshot.h",
)
# Five-row alphabet, in the same idiom as Vincent's contract art.
ART = {
    "A": " ### |#   #|#####|#   #|#   #", "B": "#### |#   #|#### |#   #|#### ",
    "C": " ####|#    |#    |#    | ####", "D": "#### |#   #|#   #|#   #|#### ",
    "E": "#####|#    |#### |#    |#####", "F": "#####|#    |#### |#    |#    ",
    "G": " ####|#    |#  ##|#   #| ####", "H": "#   #|#   #|#####|#   #|#   #",
    "I": "#####|  #  |  #  |  #  |#####", "J": "#####|    #|    #|#   #| ### ",
    "K": "#   #|#  # |###  |#  # |#   #", "L": "#    |#    |#    |#    |#####",
    "M": "#   #|## ##|# # #|#   #|#   #", "N": "#   #|##  #|# # #|#  ##|#   #",
    "O": " ### |#   #|#   #|#   #| ### ", "P": "#### |#   #|#### |#    |#    ",
    "Q": " ### |#   #|#   #|#  ##| ####", "R": "#### |#   #|#### |#  # |#   #",
    "S": " ####|#    | ### |    #|#### ", "T": "#####|  #  |  #  |  #  |  #  ",
    "U": "#   #|#   #|#   #|#   #| ### ", "V": "#   #|#   #|#   #| # # |  #  ",
    "W": "#   #|#   #|# # #|## ##|#   #", "X": "#   #| # # |  #  | # # |#   #",
    "Y": "#   #| # # |  #  |  #  |  #  ", "Z": "#####|   # |  #  | #   |#####",
    "0": " ### |#  ##|# # #|##  #| ### ", "1": "  #  | ##  |  #  |  #  |#####",
    "2": "#### |    #| ### |#    |#####", "3": "#### |    #| ### |    #|#### ",
    "4": "#   #|#   #|#####|    #|    #", "5": "#####|#    |#### |    #|#### ",
    "6": " ### |#    |#### |#   #| ### ", "7": "#####|    #|   # |  #  | #   ",
    "8": " ### |#   #| ### |#   #| ### ", "9": " ### |#   #| ####|    #| ### ",
}


def label(path):
    parts = Path(path).parts
    stem = Path(path).stem
    pretty = lambda value: value.replace("_", " ").replace("-", " ")
    if parts[:2] in (("src", "apps"), ("src", "platform")) and len(parts) >= 4:
        component = parts[2]
        purpose = " - ".join(pretty(part) for part in (*parts[2:-1], stem) if part != stem) or pretty(stem)
        if stem != component:
            purpose += " - " + pretty(stem) if not purpose.endswith(pretty(stem)) else ""
    elif parts[0] in {"tests", "test", "acceptance"}:
        component = "test" if parts[0] != "acceptance" else "acceptance"
        purpose = " - ".join(pretty(part) for part in (component, *parts[1:-1], stem))
    else:
        component = parts[1] if parts[0] == "src" and len(parts) > 2 else parts[0]
        purpose = " - ".join(pretty(part) for part in (component, stem)) if component != stem else pretty(stem)
    names = {"hello_world": "HELLO", "waveshare_amoled_18": "AMOLED", "cardputer_adv": "CARDPUTER",
             "app_manager": "APPMGR", "app_store": "STORE", "acceptance": "ACCEPT"}
    art = names.get(component, re.sub(r"[^A-Z0-9]", "", component.upper()))[:14]
    return art, purpose


def with_header(path, source):
    if not re.search(r"^//  PocketOS - ", "\n".join(source.splitlines()[:35]), re.M):
        art, purpose = label(path)
        rows = ["//  " + " ".join(ART[ch].split("|")[row] for ch in art).rstrip() for row in range(5)]
        source = "\n".join(["//", *rows, "//", f"//  PocketOS - {purpose}", "//", "", ""]) + source
    # Label only the first include group; preserve include order and guards.
    if not re.search(r"^\s*// Includes\s*$", source, re.M):
        match = re.search(r"^[ \t]*#[ \t]*include\b", source, re.M)
        if match:
            source = source[:match.start()] + "// Includes\n" + source[match.start():]
    return source


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--apply", action="store_true", help="apply style instead of checking")
    parser.add_argument("--formatter", default="clang-format", help="path to clang-format 18.1.8")
    args = parser.parse_args()
    version = subprocess.check_output([args.formatter, "--version"], text=True)
    if not re.search(r"\b" + re.escape(VERSION) + r"\b", version):
        parser.error(f"expected clang-format {VERSION}, got {version.strip()}")
    paths = [p for p in subprocess.check_output(["git", "ls-files", "-z", "--", "*.cpp", "*.h"],
                                               cwd=ROOT).decode().split("\0") if p]
    changes = []
    skipped = []
    for path in paths:
        if path.startswith(PRESERVE):
            skipped.append(path)
            continue
        actual = (ROOT / path).read_bytes()
        source = with_header(path, actual.decode("utf-8"))
        # Preserve readable mask artwork; style the surrounding native packer.
        if path == "src/resources/icons/icons_32x32_1bpp.h" and "// clang-format off" not in source:
            source = source.replace("inline constexpr char ICON_SOURCE", "// clang-format off\ninline constexpr char ICON_SOURCE", 1)
            start = source.index("inline constexpr char ICON_SOURCE")
            end = source.index("\n};", start) + len("\n};")
            source = source[:end] + "\n// clang-format on" + source[end:]
        formatted = subprocess.check_output([args.formatter, "--style=file", "--assume-filename=" + str(ROOT / path)],
                                            input=source.encode("utf-8"), cwd=ROOT)
        formatted = add_review_spacing(formatted)
        if formatted != actual:
            changes.append(path)
            if args.apply:
                (ROOT / path).write_bytes(formatted)
    print(f"Vincent style: {len(paths)-len(skipped)} first-party, {len(skipped)} preserved snapshots, {len(changes)} {'updated' if args.apply else 'needing changes'}")
    if changes and not args.apply:
        print("\n".join(changes), file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
