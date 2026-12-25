#!/usr/bin/env python3
"""Check PocketOS's deliberately simple, block-style Actions configuration.

This is a repository policy check, not a general YAML parser or security scanner.
Keep workflow definitions in the existing block style so FAST needs no packages.
"""
import re
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
# Only the separately gated, tested public site deployment needs write access.
PUBLISH = "interactive-web.yml"
PUBLISH_GATE = "if: github.ref == 'refs/heads/main' && (github.event_name == 'push' || github.event_name == 'workflow_dispatch')"
ACTION = re.compile(r"^\s*(?:-\s+)?uses:\s+([^\s#]+)")


def check(name, source):
    errors = []
    lines = source.splitlines()
    if not re.search(r"^permissions:\n  contents: read\n\s*jobs:", source, re.M):
        errors.append("workflow permissions must explicitly be contents: read")
    job = ""
    job_start = 0
    for i, line in enumerate(lines):
        if re.fullmatch(r"  [\w-]+:", line):
            job = line.strip()[:-1]
            job_start = i
        if line.strip() == "permissions:" and line != "permissions:":
            # Keep the one existing Pages deployment exception narrowly scoped.
            if not (name == PUBLISH and job == "publish" and
                    lines[i + 1:i + 3] == ["      pages: write", "      id-token: write"] and
                    (i + 3 == len(lines) or not lines[i + 3].startswith("      ")) and
                    "    " + PUBLISH_GATE in lines[job_start:i]):
                errors.append(f"line {i+1}: unexpected job permissions")
        m = ACTION.match(line)
        if not m:
            continue
        ref = m.group(1)
        if not re.fullmatch(r"[\w./-]+@[0-9a-f]{40}", ref):
            errors.append(f"line {i+1}: external action must use an immutable commit SHA")
        if ref.startswith("actions/checkout@"):
            indent = len(line) - len(line.lstrip()) + (2 if line.lstrip().startswith("- ") else 0)
            prefix = " " * indent
            j = i + 2
            fields = []
            if i + 1 < len(lines) and lines[i + 1] == prefix + "with:":
                while j < len(lines) and lines[j].startswith(prefix + "  "):
                    fields.append(lines[j].strip())
                    j += 1
            if fields.count("persist-credentials: false") != 1 or sum(
                    field.startswith("persist-credentials:") for field in fields) != 1:
                errors.append(f"line {i+1}: checkout must not persist credentials")
    return errors


def main():
    directory = ROOT / ".github/workflows"
    workflows = sorted([*directory.glob("*.yml"), *directory.glob("*.yaml")])
    if not workflows:
        raise SystemExit("No workflow definitions found")
    errors = [(p.name, error) for p in workflows for error in check(p.name, p.read_text())]
    for name, error in errors:
        print(f"{name}: {error}")
    if errors:
        raise SystemExit(1)
    print(f"FAST CI policy: {len(workflows)} workflow definitions PASS")


if __name__ == "__main__":
    main()
