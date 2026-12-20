#!/usr/bin/env python3
"""Fail the release when Core line coverage drops below the 65% floor."""

from __future__ import annotations

import argparse
import pathlib
import re


def llvm_coverage(path: pathlib.Path) -> float:
    total = next((line for line in path.read_text().splitlines()
                  if line.startswith("TOTAL")), "")
    percentages = [float(value) for value in re.findall(r"([0-9.]+)%", total)]
    if len(percentages) < 3:
        raise SystemExit("cannot parse LLVM TOTAL coverage")
    return percentages[2]


def gcov_coverage(path: pathlib.Path) -> float:
    executed = 0
    total = 0
    for report in path.glob("*.cpp.gcov"):
        text = report.read_text(errors="replace")
        source = re.search(r"Source:(.*)", text)
        if not source or "/src/core/" not in source.group(1):
            continue
        for line in text.splitlines():
            fields = line.split(":", 2)
            if len(fields) != 3 or not fields[1].strip().isdigit():
                continue
            count = fields[0].strip()
            if count == "-":
                continue
            total += 1
            if count not in ("#####", "=====") and int(count.rstrip("*")) > 0:
                executed += 1
    if total == 0:
        raise SystemExit("cannot parse gcov Core reports")
    return executed * 100.0 / total


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("kind", choices=("llvm", "gcov"))
    parser.add_argument("path", type=pathlib.Path)
    parser.add_argument("--minimum", type=float, default=65.0)
    args = parser.parse_args()
    coverage = (llvm_coverage(args.path) if args.kind == "llvm"
                else gcov_coverage(args.path))
    if coverage < args.minimum:
        raise SystemExit(
            f"Core line coverage {coverage:.2f}% is below {args.minimum:.2f}%")
    status = args.path.parent / "coverage.status" if args.kind == "llvm" \
        else args.path.parent.parent / "coverage.status"
    status.write_text(f"PASS {coverage:.2f}% >= {args.minimum:.2f}%\n")
    print(f"Core line coverage: PASS ({coverage:.2f}% >= {args.minimum:.2f}%)")


if __name__ == "__main__":
    main()
