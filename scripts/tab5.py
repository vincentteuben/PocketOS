#!/usr/bin/env python3
"""Build and flash the single native Tab5 target with the CI-pinned toolchain."""
import argparse
import os
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
CORE_VERSION = "6.1.18"
# Never reuse a global Core/SCons package or the old .pio/build/tab5 CMake
# state. Include the pin in the cache key so changing it is an isolated build.
TOOLCHAIN = Path(".pio") / ("tab5-core-" + CORE_VERSION)
VERSION_QUERY = "from platformio import __version__; print(__version__)"


def python_in(venv):
    if os.name == "nt":
        return venv / "Scripts" / "python.exe"
    return venv / "bin" / "python"


def build_environment(root, source=None):
    env = dict(os.environ if source is None else source)
    private = root / TOOLCHAIN
    # Inherited PlatformIO directory overrides could silently reintroduce
    # the broken SCons installation even with an isolated Python executable.
    for name in ("PLATFORMIO_CORE_DIR", "PLATFORMIO_PACKAGES_DIR",
                 "PLATFORMIO_PLATFORMS_DIR", "PLATFORMIO_CACHE_DIR",
                 "PLATFORMIO_GLOBALLIB_DIR", "PLATFORMIO_WORKSPACE_DIR",
                 "PLATFORMIO_BUILD_DIR", "PLATFORMIO_BUILD_CACHE_DIR",
                 "PLATFORMIO_LIBDEPS_DIR", "PYTHONHOME", "PYTHONPATH"):
        env.pop(name, None)
    core = private / "core"
    workspace = private / "workspace"
    venv = private / "venv"
    env.update(PLATFORMIO_CORE_DIR=str(core),
               PLATFORMIO_WORKSPACE_DIR=str(workspace),
               PLATFORMIO_BUILD_DIR=str(workspace / "build"),
               PLATFORMIO_LIBDEPS_DIR=str(workspace / "libdeps"),
               VIRTUAL_ENV=str(venv),
               PATH=str(python_in(venv).parent) + os.pathsep + env.get("PATH", ""))
    return env


def installed_version(python, root, env):
    result = subprocess.run([str(python), "-c", VERSION_QUERY], cwd=root,
                            env=env, capture_output=True, text=True)
    return result.stdout.strip() if result.returncode == 0 else None


def ensure_core(root, env):
    venv = root / TOOLCHAIN / "venv"
    python = python_in(venv)
    if not python.is_file():
        print(f"Creating private Tab5 Python environment: {venv}", flush=True)
        subprocess.run([sys.executable, "-m", "venv", str(venv)],
                       cwd=root, env=env, check=True)
    if installed_version(python, root, env) != CORE_VERSION:
        print(f"Installing pinned PlatformIO Core {CORE_VERSION}", flush=True)
        subprocess.run([str(python), "-m", "pip", "install", "--force-reinstall",
                        "platformio==" + CORE_VERSION], cwd=root, env=env, check=True)
    if installed_version(python, root, env) != CORE_VERSION:
        raise RuntimeError(f"Tab5 requires PlatformIO Core {CORE_VERSION}")
    return python


def pio_commands(action, port=None):
    build = ["run", "-e", "tab5"]
    upload = build + ["-t", "upload"]
    monitor = ["device", "monitor", "-e", "tab5"]
    if port:
        upload += ["--upload-port", port]
        monitor += ["--port", port]
    return {"build": [build], "clean": [build + ["-t", "clean"]],
            "upload": [upload], "monitor": [monitor],
            "flash": [upload, monitor]}[action]


def migrate_scanout_config(root):
    # PlatformIO retains a generated sdkconfig between builds; IDF defaults
    # don't replace existing values. Change the retired one-page value and
    # the old coarse tick rate, preserving all other settings.
    path = root / "sdkconfig.tab5"
    if not path.is_file():
        return
    original = path.read_bytes()
    old = b"CONFIG_BSP_LCD_DPI_BUFFER_NUMS=1"
    new = b"CONFIG_BSP_LCD_DPI_BUFFER_NUMS=2"
    lines = original.splitlines(keepends=True)
    def migrate(line):
        value = line.rstrip(b"\r\n")
        if value == old:
            return new + line[len(old):]
        if value.startswith(b"CONFIG_FREERTOS_HZ=") and value != b"CONFIG_FREERTOS_HZ=1000":
            return b"CONFIG_FREERTOS_HZ=1000" + line[len(value):]
        return line
    updated = b"".join(migrate(line) for line in lines)
    if updated != original:
        temporary = path.with_suffix(".tab5.scanout-tmp")
        temporary.write_bytes(updated)
        temporary.replace(path)
        print("Tab5 generated sdkconfig: migrate DPI buffers/tick rate (retain cached toolchain)", flush=True)


def run(action, port=None, root=ROOT):
    if action in ("build", "upload", "flash"):
        migrate_scanout_config(root)
    env = build_environment(root)
    python = ensure_core(root, env)
    print(f"PocketOS Tab5 | PlatformIO {CORE_VERSION} | {env['PLATFORMIO_CORE_DIR']}",
          flush=True)
    for args in pio_commands(action, port):
        subprocess.run([str(python), "-m", "platformio", *args],
                       cwd=root, env=env, check=True)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=("build", "upload", "monitor", "flash", "clean"))
    parser.add_argument("--port", help="explicit serial port for upload/monitor/flash")
    args = parser.parse_args(argv)
    if args.port and args.action in ("build", "clean"):
        parser.error("--port is only for upload, monitor or flash")
    try:
        run(args.action, args.port)
    except subprocess.CalledProcessError as exc:
        print(f"Tab5 command failed (exit {exc.returncode}); no subsequent action started.",
              file=sys.stderr)
        return exc.returncode if exc.returncode > 0 else 1
    except (OSError, RuntimeError) as exc:
        print(f"Tab5 setup failed: {exc}", file=sys.stderr)
        return 1
    except KeyboardInterrupt:
        return 130
    return 0


if __name__ == "__main__":
    sys.exit(main())
