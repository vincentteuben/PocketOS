# Pinned dependencies for both PlatformIO and the independent host test.
from pathlib import Path
import subprocess
import hashlib
try:
    Import("env")
except NameError:
    env = None
project = Path(env.subst("$PROJECT_DIR")) if env is not None else Path(__file__).resolve().parents[3]
root = project / ".pio" / "tab5-deps"
root.mkdir(parents=True, exist_ok=True)
for name, repo, revision in (
    ("raith-ports", "vincentteuben/raith-ports", "d73862f0a63bd5ac64a924190bd5676aa2806eff"),
    ("raith", "vincentteuben/raith", "0fb60831df176d2e57f39c3e7c7279b5a497ba0c"),
    ("contracts", "vincentteuben/PocketOS-Contracts", "4fc27a97f209f231f355785defb20fee5df6c1d3"),
    ("demo", "vincentteuben/Demo", "53b94e46a6ead9dd92e0c5e413f7dce9ba1b6c9d"),
    ("rasta", "vincentteuben/rasta", "624cc32cc7e5521e9ffc41d77cff378053fa0297"),
    ("kehmra", "vincentteuben/kehmra", "1930c98814d23299bdccf5d8e73a69babee9b294"),
    ("tinyxml2", "leethomason/tinyxml2", "10.0.0"),
):
    path = root / name
    if not (path / ".git").is_dir():
        subprocess.check_call(["git", "clone", "--no-checkout", "https://github.com/" + repo + ".git", str(path)])
    if subprocess.call(["git", "-C", str(path), "checkout", "--detach", revision]):
        subprocess.check_call(["git", "-C", str(path), "fetch", "origin", revision])
        subprocess.check_call(["git", "-C", str(path), "checkout", "--detach", revision])
    expected = subprocess.check_output(["git", "-C", str(path), "rev-parse", revision + "^{commit}"], text=True).strip()
    if subprocess.check_output(["git", "-C", str(path), "rev-parse", "HEAD"], text=True).strip() != expected:
        raise RuntimeError("Unexpected revision: " + name)
# TAB5-specific DSI headers now come from the independently qualified port.
# Keep the common runtime pin and make the hardware header resolution explicit.
port_include = root / "raith-ports/targets/tab5/overlay/include"
for name, digest in (
    ("tab5_framebuffer.h", "a6c3be618c228ad3b08461d4bbc43ac852a6f349"),
    ("tab5_rotate.h", "f6a3013c46f84929d1d5821d6bb44689dfb1ae62"),
):
    data = (port_include / name).read_bytes().replace(b"\r\n", b"\n")
    actual = hashlib.sha1(b"blob " + str(len(data)).encode() + b"\0" + data).hexdigest()
    if actual != digest:
        raise RuntimeError("TAB5 port header differs from qualified baseline: " + name)
print("TAB5 | RAITH-Ports header provenance PASS")
crown = (root / "kehmra/design/crown.svg").read_text(encoding="utf-8")
(root / "crown_svg.h").write_text('static const char crown_svg[] = R"CROWN_SVG(' + crown + ')CROWN_SVG";\n', encoding="utf-8")
if env is not None:
    env.Prepend(CPPPATH=[str(port_include)])
    env.Append(CPPPATH=[str(root / p) for p in ("raith/include","rasta/include","contracts","kehmra/include","tinyxml2","demo/src","demo/web")] + [str(root)])
