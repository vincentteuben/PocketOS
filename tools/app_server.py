#!/usr/bin/env python3
"""Dependency-free PocketOS .pos package server.

Run from a directory containing prebuilt .pos files:
    python3 tools/app_server.py --directory packages --port 8088
"""

from argparse import ArgumentParser
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path


def main() -> None:
    parser = ArgumentParser()
    parser.add_argument("--directory", default="packages")
    parser.add_argument("--bind", default="127.0.0.1")
    parser.add_argument("--port", type=int, default=8088)
    args = parser.parse_args()
    directory = Path(args.directory)
    directory.mkdir(parents=True, exist_ok=True)
    handler = lambda *a, **kw: SimpleHTTPRequestHandler(  # noqa: E731
        *a, directory=str(directory), **kw
    )
    print(f"PocketOS app server: http://{args.bind}:{args.port}")
    ThreadingHTTPServer((args.bind, args.port), handler).serve_forever()


if __name__ == "__main__":
    main()
