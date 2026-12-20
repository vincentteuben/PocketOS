#!/usr/bin/env python3
"""Validate current-version Waveshare compile and physical test attestations."""

from __future__ import annotations

import pathlib
import re
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
ITEMS = [
    "boot", "touch", "gestures", "home", "quick_actions", "silk_transitions",
    "portrait", "landscape", "rotation_redraw", "audio_tone", "volume",
    "microphone", "battery_power", "rtc", "imu", "level_orientation",
    "sd_read", "sd_write", "wifi", "http_get", "pos_fetch", "pos_run",
    "repl_serial", "restart", "launcher_catalogue", "fullscreen",
    "flappy_no_brakes", "soak",
]


def read(path: pathlib.Path) -> dict[str, str]:
    if not path.exists():
        raise SystemExit(f"missing release evidence: {path.relative_to(ROOT)}")
    values: dict[str, str] = {}
    for line in path.read_text(encoding="utf-8").splitlines():
        if "=" in line:
            key, value = line.split("=", 1)
            values[key.strip()] = value.strip()
    return values


def main() -> int:
    version_text = (ROOT / "src/pocketos/version.h").read_text(encoding="utf-8")
    version = re.search(r'POCKETOS_VERSION_STRING "([^"]+)"', version_text).group(1)
    commit = subprocess.check_output(
        ["git", "rev-parse", "HEAD"], cwd=ROOT, text=True).strip()
    compile_values = read(ROOT / ".release-evidence/waveshare-compile.env")
    hardware = read(ROOT / ".release-evidence/waveshare-hardware.env")
    for values, name in ((compile_values, "compile"), (hardware, "hardware")):
        if values.get("version") != version or values.get("commit") != commit:
            raise SystemExit(f"stale Waveshare {name} evidence")
    if not hardware.get("tester"):
        raise SystemExit("hardware evidence has no tester")
    if int(hardware.get("soak_minutes", "0")) < 60:
        raise SystemExit("hardware soak must be at least 60 minutes")
    missing = [item for item in ITEMS if hardware.get(item) != "PASS"]
    if missing:
        raise SystemExit("hardware checks not passed: " + ", ".join(missing))
    print("Waveshare compile and physical hardware acceptance: PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())
