"""Native x64 Windows PlatformIO build; no shell required."""
Import("env")
import os
import shutil
import subprocess
import urllib.request
import zipfile
from pathlib import Path

root = Path(env.subst("$PROJECT_DIR"))
deps = root / ".pio" / "windows-deps"
deps.mkdir(parents=True, exist_ok=True)
if os.name != "nt":
    raise RuntimeError("raith_windows requires Windows x64")
# Provision the same pinned standalone x64 toolchain on clean Windows hosts.
# No system installation, registry changes or global PATH changes.
import hashlib
import re
import tempfile
tag = "14.2.0posix-12.0.0-ucrt-r3"
asset = "winlibs-x86_64-posix-seh-gcc-14.2.0-mingw-w64ucrt-12.0.0-r3.zip"
url = "https://github.com/brechtsanders/winlibs_mingw/releases/download/" + tag + "/" + asset
toolchain = deps / ("winlibs-" + tag)
override = os.environ.get("POCKETOS_MINGW_BIN")
if override:
    compiler = Path(override).resolve()
else:
    compiler = toolchain / "mingw64/bin"
    if not (toolchain / ".complete").is_file() or not (compiler / "g++.exe").is_file():
        print("Provisioning pinned WinLibs GCC 14.2.0 x64 (first build)", flush=True)
        with urllib.request.urlopen(url + ".sha256", timeout=60) as response:
            checksum = response.read(4096).decode("ascii").strip()
        match = re.search(r"\b[0-9a-fA-F]{64}\b", checksum)
        if not match:
            raise RuntimeError("Invalid upstream WinLibs SHA256")
        with tempfile.TemporaryDirectory(dir=deps) as tmp:
            archive = Path(tmp) / asset
            urllib.request.urlretrieve(url, str(archive))
            digest = hashlib.sha256()
            with archive.open("rb") as stream:
                for block in iter(lambda: stream.read(1024 * 1024), b""):
                    digest.update(block)
            if digest.hexdigest() != match.group(0).lower():
                raise RuntimeError("WinLibs SHA256 mismatch")
            # Extract directly to the final directory. Windows can deny a
            # directory rename while antivirus scans freshly extracted binaries.
            # The marker is written only after successful extraction.
            toolchain.mkdir(parents=True, exist_ok=True)
            marker = toolchain / ".complete"
            marker.unlink(missing_ok=True)
            with zipfile.ZipFile(archive) as z:
                z.extractall(toolchain)
            if not (compiler / "g++.exe").is_file():
                raise RuntimeError("Unexpected WinLibs archive layout")
            marker.touch()
exe = compiler / "g++.exe"
if not exe.is_file():
    raise RuntimeError("x64 MinGW compiler missing: " + str(exe))
triple = subprocess.check_output([str(exe), "-dumpmachine"], text=True).strip()
if not triple.startswith("x86_64") or "mingw" not in triple:
    raise RuntimeError("Expected x64 MinGW, found " + triple)
env.PrependENVPath("PATH", str(compiler))
env.Replace(CC=str(compiler / "gcc.exe"), CXX=str(compiler / "g++.exe"), AR=str(compiler / "ar.exe"), RANLIB=str(compiler / "ranlib.exe"))
git = shutil.which("git")
if not git:
    raise RuntimeError("Git for Windows is required on PATH")
for name, repo, revision in [
    ("raith", "raith", "bd600ba610f2ec8f05d25912bbdf9dca6ff0e8cb"),
    ("contracts", "PocketOS-Contracts", "4fc27a97f209f231f355785defb20fee5df6c1d3"),
    ("atum", "atum", "235cc76ee0e51faa3487a875a4f2c26d9e31c93a"),
    ("demo", "Demo", "459c9fabc9bf0221f3f61367e2a2a23c059c7b6b"),
]:
    path = deps / name
    if not (path / ".git").is_dir():
        subprocess.check_call([git, "clone", "--no-checkout", "https://github.com/vincentteuben/" + repo + ".git", str(path)])
    if subprocess.call([git, "-C", str(path), "checkout", "--detach", revision]):
        subprocess.check_call([git, "-C", str(path), "fetch", "origin", revision])
        subprocess.check_call([git, "-C", str(path), "checkout", "--detach", revision])
    if subprocess.check_output([git, "-C", str(path), "rev-parse", "HEAD"], text=True).strip() != revision:
        raise RuntimeError("Unexpected dependency revision: " + name)
    if subprocess.check_output([git, "-C", str(path), "status", "--porcelain"], text=True).strip():
        raise RuntimeError("Modified pinned dependency: " + name)
for header in ("Resource.h", "ResourceManager.h", "File.h"):
    if (root / "src/pocketos/contracts" / header).read_bytes() != (deps / "contracts" / header).read_bytes():
        # Git for Windows can check out text with CRLF; compare normalized text.
        if (root / "src/pocketos/contracts" / header).read_text() != (deps / "contracts" / header).read_text():
            raise RuntimeError("Resource contract snapshot differs: " + header)
version = "3.2.28"
sdk_root = deps / ("SDL3-" + version)
if not (sdk_root / ".complete").exists():
    sdk_root.mkdir(exist_ok=True)
    archive = deps / ("SDL3-" + version + ".zip")
    urllib.request.urlretrieve("https://github.com/libsdl-org/SDL/releases/download/release-" + version + "/SDL3-devel-" + version + "-mingw.zip", str(archive))
    with zipfile.ZipFile(archive) as z:
        z.extractall(sdk_root)
    (sdk_root / ".complete").touch()
sdk = next((p for p in sdk_root.rglob("x86_64-w64-mingw32") if (p / "include/SDL3/SDL.h").is_file() and (p / "lib/libSDL3.dll.a").is_file()), None)
if sdk is None:
    raise RuntimeError("SDL3 x64 SDK missing")
# Build the exact same isolated Demo logo library as Linux. CMake keeps the
# concrete RASTA Display ABI distinct from the PocketOS Display contract.
cmake = shutil.which("cmake")
if not cmake:
    raise RuntimeError("CMake is required for SPECTACLE; install it and reopen the terminal")
demo_build = deps / "demo-build-459c9fa"
build_env = dict(os.environ)
build_env["PATH"] = str(compiler) + os.pathsep + build_env.get("PATH", "")
make = compiler / "mingw32-make.exe"
generator = ["-G", "MinGW Makefiles", "-DCMAKE_MAKE_PROGRAM=" + str(make)] if make.is_file() else ["-G", "Ninja"]
if not make.is_file() and not shutil.which("ninja", path=build_env["PATH"]):
    raise RuntimeError("Install Ninja or use WinLibs with mingw32-make")
def configure_demo():
    subprocess.check_call([cmake, "-S", str(deps / "demo"), "-B", str(demo_build), *generator,
        "-DDEMO_HEADLESS=ON", "-DBUILD_SHARED_LIBS=OFF", "-DCMAKE_BUILD_TYPE=Release",
        "-DCMAKE_CXX_COMPILER=" + str(exe), "-DCMAKE_CXX_FLAGS=-O2"], env=build_env)
try:
    configure_demo()
except subprocess.CalledProcessError:
    # FetchContent can leave a partial Git checkout after a failed clone.
    # Reset only the generated Demo build tree and retry once.
    print("Demo configure failed; resetting generated build cache and retrying once", flush=True)
    shutil.rmtree(demo_build)
    configure_demo()
subprocess.check_call([cmake, "--build", str(demo_build), "--target", "logo", "--parallel", "2"], env=build_env)
logo = demo_build / "liblogo.a"
xml = demo_build / "_deps/tinyxml2-build/libtinyxml2.a"
if not logo.is_file() or not xml.is_file():
    raise RuntimeError("SPECTACLE static libraries missing")
env.Append(CPPPATH=[str(deps), str(deps / "raith/include"), str(deps / "contracts"), str(deps / "atum/include"), str(sdk / "include")])
env.Append(LIBS=[env.File(str(logo)), env.File(str(xml)), env.File(str(sdk / "lib/libSDL3.dll.a")), "psapi"])
env.Append(LINKFLAGS=["-static-libgcc", "-static-libstdc++"])
def copy_runtime(source, target, env):
    out = Path(str(target[0])).parent
    shutil.copy2(sdk / "bin/SDL3.dll", out / "SDL3.dll")
    for dll in ("libwinpthread-1.dll",):
        if (compiler / dll).is_file():
            shutil.copy2(compiler / dll, out / dll)
env.AddPostAction("$BUILD_DIR/${PROGNAME}$PROGSUFFIX", copy_runtime)
def run(source, target, env):
    executable = Path(env.subst("$BUILD_DIR/${PROGNAME}$PROGSUFFIX")).resolve()
    if not (executable.parent / "raith-boot.bin").exists():
        subprocess.check_call([str(executable), "--install"], cwd=executable.parent)
    subprocess.check_call([str(executable)], cwd=executable.parent)
env.AddCustomTarget("pocketos_run", "$BUILD_DIR/${PROGNAME}$PROGSUFFIX", run, title="Run PocketOS", always_build=True)
