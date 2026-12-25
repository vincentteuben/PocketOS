"""PlatformIO entry point for the existing pinned host/WASM pipelines."""
Import("env")
import os
import shlex
import shutil
import subprocess
from pathlib import Path

root = Path(env.subst("$PROJECT_DIR"))
args = shlex.split(env.GetProjectOption("custom_pocketos_args", ""))

def invoke(arguments):
    shell = shutil.which("sh")
    if not shell:
        raise RuntimeError("PocketOS host pipelines require a POSIX shell (MSYS2 on Windows)")
    subprocess.check_call([shell, "build.sh", *arguments], cwd=str(root))

def build(source, target, env):
    invoke(args)

env.AddCustomTarget("pocketos_build", None, build,
                    title="Build PocketOS", description="Run the pinned target pipeline",
                    always_build=True)

if env.subst("$PIOENV") in ("raith_linux", "raith_windows", "raith_linux_xl", "linux_console"):
    def run(source, target, env):
        invoke([args[0], "run"])
    def test(source, target, env):
        invoke([args[0], "test"])
    env.AddCustomTarget("pocketos_run", None, run, title="Run PocketOS", always_build=True)
    env.AddCustomTarget("pocketos_test", None, test, title="Test PocketOS", always_build=True)
elif env.subst("$PIOENV") == "linux_sdl":
    def run(source, target, env):
        invoke([])
        subprocess.check_call([str(root / "build" / "PocketOS")], cwd=str(root))
    env.AddCustomTarget("pocketos_run", None, run, title="Run PocketOS", always_build=True)
