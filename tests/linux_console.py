#!/usr/bin/env python3
"""Exercise the actual Linux executable, including its terminal and VM."""
import os
from pathlib import Path
import pty
import re
import select
import struct
import subprocess
import sys
import tempfile
import time

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from pvm_contract_examples import load_operations  # noqa: E402
from pvm_target_matrix import LINUX_STATUS  # noqa: E402
from pvm_asm import assemble  # noqa: E402

EXE = Path(sys.argv[1]).resolve()
VERSION = re.search(r'^#define POCKETOS_VERSION_STRING "([^"]+)"',
                    (ROOT / "src/pocketos/version.h").read_text(), re.M).group(1)
ENV = {key: value for key, value in os.environ.items()
       if key not in ("DISPLAY", "WAYLAND_DISPLAY", "SDL_VIDEO_DRIVER", "SDL_AUDIO_DRIVER")}


def check(condition, message, output=""):
    if not condition:
        raise AssertionError(f"{message}\n{output}")


def run(commands, code=0):
    result = subprocess.run([EXE], input=commands, text=True, capture_output=True,
                            env=ENV, timeout=15)
    check(result.returncode == code, f"unexpected exit {result.returncode}",
          result.stdout + result.stderr)
    return result.stdout


def package(path, body, entries=(0, 0, 0, 0), size=512):
    path.write_bytes(b"PVM1" + struct.pack("<6H", size, len(body), *entries) + body)
    return f'vm load "{path}"\n'


def const(addr, value):
    return b"\x09" + struct.pack("<HI", addr, value)


def contract(op, addr, length, output=128, cap=32, result=504):
    return b"\x13" + struct.pack("<6H", op, addr, length, output, cap, result)


def assert_contract(output, op, status, size=None, data=None):
    line = rf"^Contract {op}: ABI {status}, " + (str(size) if size is not None else r"\d+") + r" bytes$"
    if data is not None:
        line += "\n" + re.escape(data)
    check(re.search(line, output, re.M), f"Contract {op} status/output", output)


def test_tty():
    master, slave = pty.openpty()
    proc = subprocess.Popen([EXE], stdin=slave, stdout=slave, stderr=slave, env=ENV)
    os.close(slave)

    def until(fragment):
        data = b""
        deadline = time.monotonic() + 6
        while fragment not in data and time.monotonic() < deadline:
            if select.select([master], [], [], 0.1)[0]:
                data += os.read(master, 8192)
        check(fragment in data, f"TTY did not reach {fragment!r}", repr(data))
        return data

    try:
        until(b"PocketOS> ")
        os.write(master, b"version\n")
        check(f"PocketOS {VERSION}".encode() in until(b"PocketOS> "), "TTY command output")
        os.write(master, b"\x04")  # EOF in the Linux canonical terminal.
        check(proc.wait(timeout=5) == 0, "TTY EOF exit")
    finally:
        if proc.poll() is None:
            proc.kill()
            proc.wait()
        os.close(master)


def main():
    libs = subprocess.check_output(["ldd", EXE], text=True)
    check(not re.search(r"lib(?:SDL\d*|X11|wayland|GL|EGL)", libs, re.I), "graphical dependency", libs)
    output = run("help\ncore status\nregistry list\ncore fps 25\nregistry get /SYSINFO/target_fps\n"
                 "service set SYSINFO animations false\nregistry get /SYSINFO/animations\n"
                 "registry list /STORAGE\nreset\ncore status\nversion")  # EOF without newline.
    for expected in ("PocketOS ready", "framebuffer 0 bytes", "CORE /version",
                     "DRIVERS /SERIAL/ready", "SERVICES /SYSINFO/version", "APPS /VMHOST/description",
                     "SERVICES /STORAGE/ready [BOOL] = true", "25", "false", f"PocketOS {VERSION}", "vm call"):
        check(expected in output, f"missing {expected}", output)
    check(output.count("linux_console | NO DISPLAY") == 2, "reset did not reboot", output)
    check("gfx clear" not in output, "graphics help exposed", output)

    # Every frozen operation traverses the actual target's VM bridge.
    rows = load_operations()
    commands = "vm allow all\n" + "".join(
        f"vm call {row['id']} {row['example'].hex()}\n" for row in rows)
    output = run(commands)
    ids = re.findall(r"^Contract (\d+): ABI (-?\d+), (\d+) bytes$", output, re.M)
    check(len(ids) == len(rows) == 87, "missing or duplicated Contract routes", output)
    for row, (operation, status, size) in zip(rows, ids):
        check(int(operation) == row["id"], "Contract order", output)
        check(int(status) == LINUX_STATUS[row["id"]],
              f"Linux target matrix changed for {row['name']}", output)
        if row["privileged"]:
            check((int(status), int(size)) == (-3, 0), "privileged operation escaped", output)
    for operation in (25, 26, 27, 28, 29, 30, 31, 32, 33):
        assert_contract(output, operation, -4, 0)
    for operation in (15, 16, 17, 21, 59, 60, 72, 73, 80, 83, 84):
        assert_contract(output, operation, 0)

    # The frozen checker is also an operator command on the real device.
    output = run("vmcheck\nvmcheck verbose\nvmcheck\n")
    check(output.count("Opcodes: 22/22 | Contract IDs: 87/87 | Guards: 6/6") == 3 and
          output.count("PVM1 V1 SMOKE PASS | 0 failed |") == 3, "V1 compliance summary", output)
    for group, expected in (("OP", range(22)), ("ID", range(1, 88)), ("GUARD", range(1, 7))):
        reported = re.findall(rf"^{group} (\d+) PASS +.+$", output, re.M)
        check(list(map(int, reported)) == list(expected), f"V1 {group} coverage", output)
    check(not re.search(r"^(OP|ID|GUARD) \d+ FAIL", output, re.M), "V1 failure report", output)

    # Assemble and execute a complete public developer example, not hand-coded
    # bytes. Two taps count; a swipe is ignored, but event fields are recorded.
    with tempfile.TemporaryDirectory(prefix="pocketos-button-") as directory:
        path = Path(directory) / "button.pvm"
        source = (ROOT / "examples/pvm/button.pvmasm").read_text()
        path.write_bytes(assemble(source))
        output = run(f'vm allow 24\nvm load "{path}"\nvm start\nvm tick\n'
                     "vm event 0 17 20\nvm event 1 4 5\n"
                     "vm event 0 -12 23 -4 5 630\nvm mem 0 40\n"
                     "vm mem 48 8\nvm output\nvm stop\n")
        expected = struct.pack("<IIIiiiiIII", 2, 1, 0, -12, 23, -4, 5, 630, 5, 1).hex(" ")
        check(expected in output, "assembled button event fields/counter", output)
        check("00 00 00 00 04 00 00 00" in output, "button recoverable Contract result", output)
        check("VM output (10 bytes): 43 4c 49 43 4b 43 4c 49 43 4b" in output,
              "two real guest Console writes", output)
        check(re.search(r"pc=\d+ opcode=0x[0-9a-f]{2} instructions=\d+ elapsed=\d+ us", output),
              "VM diagnostics", output)
        # Default-deny grants leave the button functional but suppress Console.
        output = run(f'vm load "{path}"\nvm start\nvm event 0 1 2\n'
                     "vm mem 0 4\nvm mem 36 4\nvm mem 48 8\nvm output\nvm stop\n")
        check("01 00 00 00" in output and "fd ff ff ff 00 00 00 00" in output and
              "VM output (0 bytes):" in output, "button handles a denied Console", output)
        # Native graphics package validates despite the headless target.
        source = (ROOT / "examples/pvm/graphics_button.pvmasm").read_text()
        path.write_bytes(assemble(source))
        output = run(f'vm load "{path}"\nvm start\n', 1)
        check("VM Loaded: Ready" in output and "HostFailure, ABI -4" in output,
              "graphics example assembled and validated; unavailable no-video provider", output)

    if "--fast" in sys.argv[2:]:
        print("linux_console FAST: no display, zero framebuffer, Registry/reset, all 87 target matrix statuses, assembled button and PVM1 V1 checker PASS")
        return

    output = run("vm call 83\nvm allow 83\nvm call 83\nvm revoke\nvm call 83\n")
    check(output.count("Contract 83: ABI -3, 0 bytes") == 2, "default deny/revoke", output)
    assert_contract(output, 83, 0, 8)

    output = run("vm allow all\nvm input 6869\nvm call 22\nvm call 23 02000000\n"
                 "vm call 22\nvm call 24 6869\nvm output\n"
                 "vm call 42 0161616263\nvm call 44 61\nvm call 43 016178797a\n"
                 "vm call 44 61\nvm call 47 016162\nvm call 48\nvm call 45 62\n"
                 "vm call 44 62\nvm call 44 2e2e2f736563726574\n")
    assert_contract(output, 22, 0, 4, "02 00 00 00")
    assert_contract(output, 22, 0, 4, "00 00 00 00")
    assert_contract(output, 23, 0, 6, "02 00 00 00 68 69")
    check("VM output (2 bytes): 68 69" in output, "guest Console isolation", output)
    assert_contract(output, 44, 0, 8, "00 03 00 00 00 61 62 63")
    assert_contract(output, 44, 0, 8, "00 03 00 00 00 78 79 7a")
    assert_contract(output, 48, 0, 6, "00 01 00 00 01 62")
    assert_contract(output, 44, 0, 5, "01 00 00 00 00")
    assert_contract(output, 44, -1, 0)

    with tempfile.TemporaryDirectory(prefix="pocketos-console-") as directory:
        path = Path(directory) / "guest file.pvm"

        # Init/Update/Event/Exit all hit the canonical runtime; memory persists.
        init = const(0, 7) + const(4, 1) + b"\0"
        update = b"\x0a" + struct.pack("<3H", 0, 0, 4) + b"\0"
        event = b"\x03" + struct.pack("<H", 8) + b"\0"
        exit_code = const(12, 42) + b"\0"
        entry = (0, len(init), len(init + update), len(init + update + event))
        load = package(path, init + update + event + exit_code, entry, 16)
        output = run(load + "vm start\nvm tick\nvm event 1 17 20\nvm stop\nvm mem\n")
        check("VM Exited: Halted" in output and
              "08 00 00 00 01 00 00 00 11 00 00 00 2a 00 00 00" in output, "VM lifecycle", output)

        # Denied registry reads fault; the exact operator grant enables them.
        body = b"\x04" + struct.pack("<HBB", 0, 7, 7) + b"SYSINFOversion\0"
        load = package(path, body, size=44)
        output = run(load + "vm start\n", 1)
        check("VM Faulted: HostFailure, ABI -3" in output, "registry denied", output)
        output = run("vm grant read SYSINFO version\n" + load + f"vm start\nvm mem 0 {5 + len(VERSION)}\nvm stop\n")
        expected = (bytes([4, 0, 0, 0]) + VERSION.encode() + b"\0").hex(" ")
        check(expected in output, "registry read", output)

        # A schema-checked write: set target FPS to 25 via the VM, not the host.
        body = b"\x06" + struct.pack("<HBI", 0, 2, 25) + b"\x05" + struct.pack("<HBB", 0, 7, 10)
        body += b"SYSINFOtarget_fps\0"
        load = package(path, body, size=44)
        output = run("vm grant write SYSINFO target_fps\n" + load +
                     "vm start\nregistry get /SYSINFO/target_fps\nvm stop\n")
        check(re.search(r"> registry get /SYSINFO/target_fps\n/SYSINFO/target_fps = 25\n", output), "registry write", output)

        # Use the returned File token, retain the lease across lifecycle calls,
        # and verify that Exit releases it and the resulting guest file exists.
        init = const(0, int.from_bytes(b"\x02log", "little")) + contract(41, 0, 4, cap=5) + b"\0"
        update = b"\x0a" + struct.pack("<3H", 0, 129, 64)
        update += const(4, int.from_bytes(b"abc\0", "little")) + contract(35, 0, 7, cap=5) + b"\0"
        exit_code = contract(40, 0, 4, cap=1) + b"\0"
        entries = (0, len(init), len(init + update), len(init + update))
        load = package(path, init + update + exit_code, entries)
        output = run("vm allow all\n" + load + "vm start\nvm tick\nvm stop\nvm call 44 6c6f67\n")
        assert_contract(output, 44, 0, 8, "00 03 00 00 00 61 62 63")

        # Malformed package invalidates the previously loaded code. Old code
        # cannot accidentally be started after a rejected load.
        bad = Path(directory) / "bad.pvm"
        bad.write_bytes(b"BAD")
        output = run(load + f'vm load "{bad}"\nvm start\nvm status\n', 1)
        check("InvalidPackage" in output and "VM Active" not in output, "invalid package reuse", output)

        body = b"\x0c\x00\x00"  # Infinite branch must hit the canonical VM budget.
        load = package(path, body)
        output = run(load + "vm start\n", 1)
        check("BudgetExceeded" in output, "VM instruction bound", output)

        load = package(path, b"\x01\x00\x00\0")  # Legacy graphics opcode.
        output = run(load + "vm start\n", 1)
        check("HostFailure, ABI -4" in output, "headless legacy graphics", output)

    output = run("vm allow 81\nvm grant read SYSREG row0_value\nvm call 88\n"
                 + "x" * 4097 + "version\nversion\n", 1)
    check("privileged Contract operation cannot be granted" in output and
          "private Registry projection" in output and "oversized input line" in output
          and output.count("> version") == 1, "invalid input handling", output)
    test_tty()
    print("linux_console: real headless boot, TTY/EOF/reset, Registry, all 87 VM routes, "
          "guest IO/files, permissions, malformed packages and budget PASS")


if __name__ == "__main__":
    main()
