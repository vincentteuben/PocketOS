#!/usr/bin/env python3
"""Generate the PVM1 target capability inventory from reviewed test evidence."""
import argparse
from pathlib import Path
from pvm_contract_examples import load_operations

DOC = Path(__file__).resolve().parents[1] / "doc/VM_TARGET_CAPABILITIES.md"

# Native headless Linux: canonical sample payloads, ID order, trusted grants.
LINUX_GROUPS = {
    0: {15, 16, 17, 21, 22, 23, 24, *range(41, 49), 59, 60, 72, 73, 80, 83, 84},
    -1: set(range(34, 41)),
    -3: {*range(6, 12), *range(64, 68), 81, 82},
    -4: {*range(1, 6), *range(12, 15), *range(25, 34), *range(49, 59),
         *range(61, 64), *range(68, 72), *range(75, 80), *range(85, 88)},
    -6: {74},
    -7: {18, 19, 20},
}
LINUX_STATUS = {operation: status for status, ids in LINUX_GROUPS.items() for operation in ids}
assert len(LINUX_STATUS) == sum(map(len, LINUX_GROUPS.values())) == 87

# RAITH NULL has explicit provider and TCP loopback acceptance for these IDs.
# The same operations depend on the optional exact dispatcher.
EXTENDED = {*range(1, 5), *range(12, 25), 45, 47, 48, *range(49, 64),
            *range(75, 80), *range(85, 88)}
PRIVILEGED = {*range(6, 12), 81, 82}


def document():
    introduction = """# PVM1 target capability matrix

An ID identifies a wire route, not a physical capability. This is a per-operation
source/test inventory; never use it to bypass the VM allowlist, native app
permissions, provider readiness or actual ABI result. Firmware on devices is
not qualified by this matrix.

| Target/profile | Dispatcher and evidence |
| --- | --- |
| Linux console | Real headless executable; all 87 sample ABI results checked by FAST; RAM-only storage and read-only UTC clock. |
| RAITH NULL | Simulated providers; explicit extended-operation and TCP loopback acceptance in its target executable. |
| RAITH Linux / Windows (including XL) | Extended dispatcher compiled; readiness and native provider behavior require separate target tests. |
| Native Linux SDL, Android, native TAB5, Cardputer ADV, Waveshare AMOLED, interactive WASM | Base dispatcher: common routes are provider-dependent; optional exact routes report missing capability by default. |
| FAST | Host Core fixture with mock exact providers enabled; not a device target. |

The following common-route provider wiring is a **source** inventory for the
other targets. Ready hardware, current app permissions and valid request sizes
are still required. "No" here means no corresponding exact platform hook, not
that the device lacks that hardware or its legacy PocketOS API.

| Target | Display 25–33 | Timer 83/84 (exact 64-bit) | Scoped File/Filesystem 34–42, 44, 46 | Safe update 43 |
| --- | --- | --- | --- | --- |
| Linux console | No display | Host monotonic | RAM | RAM |
| RAITH NULL / Linux / Windows | Logical RGB565 | Monotonic | Guest filesystem | Safe RAM/image replacement |
| Native Linux SDL | Logical RGB565 | Monotonic | No stream hook | No |
| TAB5 native | Logical RGB565 | Monotonic | No stream hook (legacy SD whole-file API separate) | No |
| Android native | Logical RGB565 | Monotonic | No stream hook (legacy host files separate) | No |
| Cardputer ADV | Logical RGB565 | No exact 64-bit hook | No stream hook | No |
| Waveshare AMOLED | Logical RGB565 | No exact 64-bit hook | Optional read-only SD candidate | No |
| Interactive WASM | Logical RGB565 | No exact 64-bit hook | No stream hook (legacy guest storage separate) | No |

Display.pixels requires the entire RGB565 frame in its bounded result span; most
displays exceed it. Lack of the exact 64-bit Timer wire provider does not mean
the VM has no execution clock: the native adapter's trusted 32-bit wrapping
clock remains independent of the guest-visible Timer64 operations.

Linux's numeric entries below are **expected sample ABI statuses**, not permission
grants. 0 = OK transport (also examine File::Result/Socket::Result), -1 = invalid
argument (the one-shot sample File token is stale/unopened), -3 = permission
denied, -4 = capability missing, -6 = not found, -7 = backend failure.
Linux's network operations are -3 because VMHOST has no Network permission;
Clock setters return -7 because the host is read-only. Legitimate File tokens
work during a stateful VM lifecycle; the sample resource is absent. RAITH NULL
acceptance covers marked extended routes, but the complete camera image exceeds
the PVM payload. The remaining common routes require provider-specific checks.

For targets without the extended dispatcher, the 'base build' column identifies
the routes which can run when their Core provider is present. Filesystem.update
additionally needs an explicitly safe replacement provider; stream-only targets
must report CAPABILITY_MISSING rather than truncate the original.

| ID | Operation | Linux console sample | RAITH NULL acceptance | Base build |
| ---: | --- | ---: | --- | --- |
"""
    lines = [introduction.rstrip()]
    for row in load_operations():
        op, name = row["id"], row["name"]
        assert row["privileged"] == (op in PRIVILEGED)
        if op in PRIVILEGED:
            null, base = "Denied", "Denied"
        elif op in EXTENDED:
            null = "Buffer too small" if op == 14 else "TCP loopback" if 75 <= op <= 79 else "Simulated"
            base = "Missing"
        else:
            null, base = "Provider dependent", "Provider dependent"
        lines.append(f"| {op} | {name} | {LINUX_STATUS[op]} | {null} | {base} |")
    lines.append("""
Generated by [tools/pvm_target_matrix.py](../tools/pvm_target_matrix.py).
FAST checks this document and executes the Linux column against actual PVM1
dispatch. RAITH NULL runs [its acceptance suite](../src/platform/raith_null/main.cpp).
Update this inventory and its actual target tests together when wiring a provider.
For wire formats and payload constraints, see [all 87 operations](VM_CONTRACT_OPERATIONS.md).
""")
    return "\n".join(lines)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="reject stale generated document")
    args = parser.parse_args()
    current = document()
    if args.check:
        if not DOC.exists() or DOC.read_text() != current:
            parser.exit(1, f"stale {DOC}; run python3 tools/pvm_target_matrix.py\n")
        print("PVM1 target capability matrix: PASS (87 operation IDs)")
    else:
        DOC.write_text(current)


if __name__ == "__main__":
    main()
