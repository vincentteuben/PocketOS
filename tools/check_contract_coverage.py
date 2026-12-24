#!/usr/bin/env python3
"""Validate the contract coverage inventory, then render/check its Markdown.

FAST runs without a network or an upstream checkout. Maintainers may additionally
pass --upstream to check every signature/blob against the exact upstream revision.
This deliberately validates documentation, not the physical hardware matrix.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys

from pvm_contract_examples import load_operations

ROOT = Path(__file__).resolve().parents[1]
MANIFEST = ROOT / "doc/CONTRACT_COVERAGE.json"
MARKDOWN = ROOT / "doc/CONTRACT_COVERAGE.md"
NAMES = ("Accelerometer Audio Bootloader Camera Clock Console Display File Filesystem GPIO "
         "Gamepad Gyroscope Http Keyboard LightSensor Memory Microphone Mouse Network Orientation "
         "Power Random Resource ResourceManager Socket System Timer Touch Vibration").split()
STORE_FILES = ("ApplicationManifest.h", "ApplicationManifest.schema.json", "MethodOfBirth.h",
               "PlaceOfBirth.h", "SparkCreator.h")
STATUSES = {"native", "adapted", "missing", "privileged", "metadata"}
VM_ROUTES = {"registry-read", "registry-control", "graphics", "system", "none"}
VENDORED = tuple(name + ".h" for name in NAMES if name not in ("Bootloader", "Display", "Network", "Orientation", "Power", "Random", "System", "Timer"))


def require(condition, message):
    if not condition:
        raise ValueError(message)


def blob(data):
    return hashlib.sha1(f"blob {len(data)}\0".encode() + data).hexdigest()


def signatures(text):
    # The canonical headers use simple, non-overloaded declarations. Capture
    # virtual declarations and the Display ctor/getters/default methods, not
    # the statements inside their inline bodies. Do not interpret comments.
    text = re.sub(r"/\*.*?\*/|//[^\n]*", "", text, flags=re.S)
    pattern = (r"^    ((?:virtual\s+|Display\s*(?=\()|(?:int|PixelFormat)\s+get_)[^;{}]*?"
               r"\([^()]*\)(?:\s*const)?)\s*(?:(?:=\s*(?:0|default)\s*;)|;|\{|:)")
    out = []
    for match in re.finditer(pattern, text, flags=re.M):
        sig = re.sub(r"\s+", " ", match.group(1)).strip()
        sig = re.sub(r"\( +", "(", sig)
        sig = re.sub(r" +\)", ")", sig)
        out.append(sig)
    return out


def inventory():
    rows = {}
    for line in (ROOT / "doc/REGISTRY_KEYS.md").read_text().splitlines():
        cols = [col.strip() for col in line.strip("|").split("|")]
        if len(cols) < 6 or cols[0] not in {"Core", "Drivers", "Services", "Apps"}:
            continue
        key = cols[0] + ":" + cols[1].strip("`")
        require(key not in rows, f"duplicate registry key {key}")
        rows[key] = {"key": key, "type": cols[2], "access": cols[3], "unit": cols[4]}
    return rows


def git_revision(path):
    return subprocess.check_output(["git", "-C", str(path), "rev-parse", "HEAD"], text=True).strip()


def validate(data, upstream=None):
    revision = data["contracts_revision"]
    require(re.fullmatch(r"[0-9a-f]{40}", revision), "invalid pinned Contracts revision")
    require(re.fullmatch(r"[0-9a-f]{40}", data["os_audit_baseline"]), "invalid OS audit baseline")
    require(data["schema_version"] == 1, "unsupported coverage schema")
    require([c["name"] for c in data["contracts"]] == NAMES, "expected exactly 29 canonical contracts in order")
    require([s["file"] for s in data["store"]["files"]] == list(STORE_FILES), "incomplete Store inventory")
    require(data["store"]["description"] and data["store"]["types"] and data["store"]["gap"], "incomplete Store metadata coverage")
    keys = inventory()
    count = 0
    if upstream:
        require(git_revision(upstream) == revision, "upstream checkout does not match pinned revision")
        require(sorted(p.stem for p in upstream.glob("*.h")) == NAMES, "upstream contract list changed")
        require(sorted(p.name for p in (upstream / "Store").iterdir() if p.suffix in {".h", ".json"}) == sorted(STORE_FILES), "upstream Store list changed")
    for s in data["store"]["files"]:
        require(re.fullmatch(r"[0-9a-f]{40}", s["blob"]), f"invalid Store hash {s['file']}")
        if upstream:
            require(blob((upstream / "Store" / s["file"]).read_bytes()) == s["blob"], f"Store drift {s['file']}")
    for row in data["store"]["registry"]:
        require(keys.get(row["key"]) == row, f"Store registry metadata drift: {row['key']}")
    lock = (ROOT / "tests/fast/contracts.lock").read_text().splitlines()
    require(revision in lock[0], "vendored contract pin differs from coverage pin")
    pinned = {p.split()[1]:p.split()[0] for p in lock if p and not p.startswith("#")}
    require(set(pinned) == {f"src/pocketos/contracts/{n}" for n in VENDORED}, "vendored contract set changed")
    for c in data["contracts"]:
        name = c["name"]
        header = name + ".h"
        require(re.fullmatch(r"[0-9a-f]{40}", c["blob"]), f"invalid header blob {name}")
        require(c["types"] and c["routes"] and c["evidence"], f"incomplete coverage {name}")
        declarations = c["lifetime"][:]
        for route in c["routes"]:
            require(route["status"] in STATUSES and route["vm"] in VM_ROUTES, f"invalid route status {name}")
            require(route["native"] and route["abi"] and route["gap"] and route["readiness"], f"incomplete route {name}")
            require(route["signatures"] or name == "Resource", f"empty operation group {name}")
            require(route["vm"] not in {"registry-read", "registry-control"} or any(r["key"].startswith("Services:") for r in route["registry"]), f"no service route for VM {name}")
            require(route["vm"] != "registry-control" or any(r["key"].startswith("Services:") and r["access"] == "control" for r in route["registry"]), f"no control route for VM {name}")
            for row in route["registry"]:
                require(keys.get(row["key"]) == row, f"registry metadata drift {name}: {row['key']}")
            for path in route["examples"]:
                require((ROOT / path).is_file(), f"missing cited example: {path}")
            declarations += route["signatures"]
            count += len(route["signatures"])
        for p in c["evidence"]:
            require((ROOT / p).is_file(), f"missing source evidence: {p}")
        require(len(declarations) == len(set(declarations)), f"duplicate declaration in {name}")
        declared_hash = hashlib.sha256("\n".join(sorted(declarations)).encode()).hexdigest()
        require(declared_hash == c["declaration_sha256"], f"pinned declaration inventory drift {name}")
        if header in VENDORED:
            path = f"src/pocketos/contracts/{header}"
            source = (ROOT / path).read_bytes()
            require(blob(source) == c["blob"] == pinned[path], f"vendored blob drift {name}")
            require(sorted(signatures(source.decode())) == sorted(declarations), f"vendored declaration coverage drift {name}")
        if upstream:
            source = (upstream / header).read_bytes()
            require(blob(source) == c["blob"], f"upstream blob drift {name}")
            require(sorted(signatures(source.decode())) == sorted(declarations), f"upstream declaration coverage drift {name}")
    return count


def render(data):
    operations = {row["name"]: row for row in load_operations()}
    lines = ["# Contract coverage — canonical inventory", "", "Generated from [CONTRACT_COVERAGE.json](CONTRACT_COVERAGE.json); do not edit this file by hand.", "",
             f"Contracts pin: [`{data['contracts_revision'][:7]}`](https://github.com/vincentteuben/PocketOS-Contracts/tree/{data['contracts_revision']}). OS audit baseline: `{data['os_audit_baseline'][:7]}` plus the PVM1 ABI-bridge sprint.", "",
             "Every public callable declaration is grouped below, including constructor/destructor declarations separately as C++ lifetime management. `native` = a fitting native path exists on at least one target; `adapted` = only a subset or semantic/format adapter exists; `missing` = no verified portable path; `privileged` = host-only, intentionally not exposed to app/VM; `metadata` = descriptor, not a callable hardware operation. These are **source** classifications, not hardware acceptance or proof every target provides the feature.", "",
             "Registry references include layer, type, access and existing unit. `control` means validated write, subject to provider and policy; `RO` means producer-only. Readiness is runtime-dependent; absent, stale or sentinel values are not proof of working hardware. The VM only accesses Services keys allowed by its host policy, not raw driver/core registries or pointers. The `registry-read`/`registry-control`/`system`/`graphics` column identifies the original dedicated transport, **not** unrestricted permission or full contract equivalence. `none` means no corresponding legacy dedicated request. Every callable operation now also has a separately classified stable CONTRACT_CALL ID (see below). The remaining native/legacy gap column preserves provider constraints from the pinned audit; the new [wire-format reference](VM_CONTRACT_OPERATIONS.md) records current Contract-call payloads and native bridge disposition. See [VM instructions](VM_INSTRUCTIONS.md), [Registry schema](REGISTRY_KEYS.md), [ABI](../src/abi/application.h) and [programmer reference](CONTRACTS.md).", ""]
    for c in data["contracts"]:
        name = c["name"]
        lines += [f"## {name}", "", f"[Header](https://github.com/vincentteuben/PocketOS-Contracts/blob/{data['contracts_revision']}/{name}.h) · [Reference]({name}.md) · blob `{c['blob'][:7]}`", "", c["types"], ""]
        if c["lifetime"]:
            lines += ["C++ lifetime (not a VM request): " + "; ".join(f"`{x}`" for x in c["lifetime"]) + ".", ""]
        lines += ["| Contract operation | Native coverage (pinned audit) | Legacy Application ABI / VM route | Audit gap | Contract-call ID / current route |", "| --- | --- | --- | --- | --- |"]
        for r in c["routes"]:
            ops = "; ".join(f"`{s}`" for s in r["signatures"]) or "Descriptor fields"
            ops = ops.replace("|", "\\|")
            call_rows = [operations[name + "." + s.split("(", 1)[0].split()[-1].strip("*")] for s in r["signatures"]]
            call_ids = "; ".join(f"{row['id']} — {row['disposition']}" for row in call_rows) or "metadata (no ID)"
            lines.append(f"| {ops} | **{r['status']}** — {r['native']} | {r['abi']}; `{r['vm']}` | {r['gap']} | {call_ids} |")
        lines += [""]
        for r in c["routes"]:
            label = ", ".join(s.split("(", 1)[0].split()[-1].strip("*") for s in r["signatures"]) or "descriptor"
            lines.append(f"- **{label}** — readiness: {r['readiness']}")
            if r["registry"]:
                lines.append("  - Registry: " + "; ".join(f"`{k['key']}` ({k['type']}, {k['access']}, {k['unit']})" for k in r["registry"]) + ".")
            else:
                lines.append("  - Registry: no direct property/command mapping.")
            if r["examples"]:
                lines.append("  - Examples/source fixtures: " + ", ".join(f"[{Path(s).name}](../{s})" for s in r["examples"]) + ".")
            else:
                lines.append("  - No native/legacy runnable example yet.")
            if r["signatures"]:
                lines.append("  - [Generated Contract-call packages and status-path tests](VM_CONTRACT_OPERATIONS.md).")
        lines += ["", "Source evidence: " + ", ".join(f"[{Path(s).name}](../{s})" for s in c["evidence"]) + ".", ""]
    store = data["store"]
    lines += ["## Store (separate metadata contracts)", "", store["description"], "", store["types"], "", "Files: " + ", ".join(f"[{s['file']}](https://github.com/vincentteuben/PocketOS-Contracts/blob/{data['contracts_revision']}/Store/{s['file']})" for s in store["files"]) + ".", "", "Related Registry: " + "; ".join(f"`{r['key']}` ({r['type']}, {r['access']})" for r in store["registry"]) + ".", "", store["gap"], "", "## Verification", "", "`python3 tools/check_contract_coverage.py --check` validates the pinned inventory and registry metadata offline. With a checkout at the exact Contracts pin, add `--upstream /path/to/PocketOS-Contracts` to verify every header blob and every declaration against upstream. This does not execute hardware.", ""]
    return "\n".join(lines)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--check", action="store_true", help="fail if generated Markdown is stale (default: regenerate)")
    p.add_argument("--upstream", type=Path, help="optional local checkout at pinned Contracts revision")
    args = p.parse_args()
    try:
        data = json.loads(MANIFEST.read_text())
        count = validate(data, args.upstream)
        markdown = render(data)
        if args.check:
            require(MARKDOWN.read_text() == markdown, "contract coverage Markdown stale; regenerate with tools/check_contract_coverage.py")
        else:
            MARKDOWN.write_text(markdown)
    except (ValueError, KeyError, OSError, subprocess.CalledProcessError) as error:
        print(f"contract coverage: FAIL: {error}", file=sys.stderr)
        return 1
    suffix = ", upstream verified" if args.upstream else ", offline"
    print(f"contract coverage: PASS ({len(NAMES)} contracts, {count} callable operations, 5 Store files{suffix})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
