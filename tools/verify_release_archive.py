#!/usr/bin/env python3
"""Reject non-source and generated build debris in a PocketOS source ZIP."""

from __future__ import annotations

import pathlib
import re
import sys
import zipfile


def main() -> int:
    if len(sys.argv) != 2:
        raise SystemExit("usage: verify_release_archive.py ARCHIVE.zip")
    archive = pathlib.Path(sys.argv[1])
    forbidden = re.compile(
        r"(^|/)(\.git|build|build-sanitize|\.pio|dist)(/|$)|"
        r"\.(o|a|so|dylib|dll|exe|elf|gcda|gcno|profraw|profdata)$|"
        r"(^|/)coverage(?:/|$)")
    with zipfile.ZipFile(archive) as source_zip:
        names = source_zip.namelist()
        invalid = [name for name in names if forbidden.search(name)]
        required = ("README.md", "LICENSE", "CHANGELOG.md", "PocketOS.md",
                    "src/pocketos/app.h", "src/pocketos/version.h")
        missing = [name for name in required
                   if not any(entry == name or entry.endswith("/" + name)
                              for entry in names)]
    if invalid:
        raise SystemExit("forbidden release entries: " + ", ".join(invalid))
    if missing:
        raise SystemExit("missing release entries: " + ", ".join(missing))
    print(f"Source archive contents: PASS ({len(names)} entries)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
