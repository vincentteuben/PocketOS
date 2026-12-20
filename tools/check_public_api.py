#!/usr/bin/env python3
"""Verify the intentionally recorded PocketOS public-header checksum."""

from __future__ import annotations

import hashlib
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
HEADERS = [
    "src/pocketos/pocket_os.h", "src/pocketos/app.h", "src/pocketos/gui.h",
    "src/pocketos/resource.h", "src/pocketos/repl.h",
    "src/pocketos/performance.h", "src/pocketos/platform.h", "src/pocketos/peripheral.h",
    "src/pocketos/game.h", "src/pocketos/version.h",
    "src/abi/application.h", "src/runtime/app_instance.h", "src/vm/vm.h",
]


def checksum() -> str:
    digest = hashlib.sha256()
    for name in HEADERS:
        digest.update(name.encode())
        digest.update((ROOT / name).read_bytes())
    return digest.hexdigest()


def main() -> int:
    actual = checksum()
    baseline = ROOT / "PUBLIC_API.sha256"
    if "--print" in sys.argv:
        print(actual)
        return 0
    if not baseline.exists() or baseline.read_text().split()[0] != actual:
        print("Public API checksum changed. Audit the headers and intentionally update PUBLIC_API.sha256.")
        return 1
    print(f"PocketOS public API freeze: PASS ({actual[:12]})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
