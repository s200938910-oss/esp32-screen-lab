#!/usr/bin/env python3
"""Build the site into dist/ and serve it locally.

Usage:
    python3 scripts/serve.py            # http://127.0.0.1:8000
    python3 scripts/serve.py --port 9000
"""

from __future__ import annotations

import argparse
import functools
import http.server
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DIST = ROOT / "dist"


class DevHandler(http.server.SimpleHTTPRequestHandler):
    def end_headers(self) -> None:
        self.send_header("Cache-Control", "no-store")
        super().end_headers()

    def log_message(self, fmt: str, *args) -> None:  # quieter logs
        sys.stdout.write("  %s\n" % (fmt % args))


def main() -> int:
    parser = argparse.ArgumentParser(description="Build and serve the WebUI locally")
    parser.add_argument("--port", type=int, default=8000)
    parser.add_argument("--bind", default="127.0.0.1")
    args = parser.parse_args()

    build = subprocess.run([sys.executable, str(ROOT / "scripts" / "build_site.py")], cwd=ROOT)
    if build.returncode != 0:
        return build.returncode

    handler = functools.partial(DevHandler, directory=str(DIST))
    http.server.ThreadingHTTPServer.allow_reuse_address = True
    try:
        httpd = http.server.ThreadingHTTPServer((args.bind, args.port), handler)
    except OSError as exc:
        print(f"error: cannot bind {args.bind}:{args.port} ({exc})", file=sys.stderr)
        return 1

    print(f"\nServing dist/ at http://{args.bind}:{args.port}/  (Ctrl+C to stop)")
    try:
        httpd.serve_forever()
    except KeyboardInterrupt:
        print("\nStopped.")
    finally:
        httpd.server_close()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
