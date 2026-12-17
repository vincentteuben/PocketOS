#!/usr/bin/env python3
"""Stage only the exact compiled runner and public protocol for Pages."""
import hashlib
import html
import json
import os
from pathlib import Path
import sys

source = Path(sys.argv[1])
site = Path(sys.argv[2])
site.mkdir(parents=True, exist_ok=True)
root = Path(__file__).resolve().parents[4]
data = source.read_bytes()
marker = b'data-public-boot="false"'
assert data.count(marker) == 1
assert all(token not in data for token in (b'@burner.wasm@', b'@raith.img@', b'@pocketos.img@', b'@public.crown@'))
data = data.replace(marker, b'data-public-boot="true"', 1)
(site / "index.html").write_bytes(data)
(site / "boot.json").write_text(json.dumps({
    "schema": "pocketos.public-boot.v1",
    "url": "https://vincentteuben.github.io/PocketOS/",
    "source_commit": os.environ["GITHUB_SHA"],
    "workflow_run": os.environ["GITHUB_RUN_ID"],
    "sha256": hashlib.sha256(data).hexdigest(),
}, indent=2) + "\n")
for source_path, name in (("llms.txt", "llms.txt"), ("LICENSE", "LICENSE"), ("license/crown.svg", "crown.svg")):
    (site / name).write_bytes((root / source_path).read_bytes())
handoff = (root / "doc/create-handoff.txt").read_bytes()
(site / "create-handoff.txt").write_bytes(handoff)
protocol = (root / "doc/public-protocol.html").read_text(encoding="utf-8")
assert protocol.count("@create.handoff@") == 1
(site / "protocol.html").write_text(protocol.replace("@create.handoff@", html.escape(handoff.decode("utf-8"))), encoding="utf-8")
(site / ".nojekyll").touch()
