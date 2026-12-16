#!/usr/bin/env python3
"""Embed only the actual compiler-generated ATUM, RAITH and PocketOS images."""
import base64
import pathlib
import sys
out = pathlib.Path(sys.argv[1])
here = pathlib.Path(__file__).parent
html = (here / "pocketos.html").read_text()
html = html.replace("/* HOST */", (here / "host.js").read_text())
crown = here.parents[3] / "license" / "crown.svg"
html = html.replace("@public.crown@", "data:image/svg+xml;base64," + base64.b64encode(crown.read_bytes()).decode("ascii"))
for name in ("burner.wasm", "raith.img", "pocketos.img"):
    token = "@" + name + "@"
    assert html.count(token) == 1
    html = html.replace(token, base64.b64encode((out / name).read_bytes()).decode("ascii"))
(out / "pocketos.html").write_text(html)
