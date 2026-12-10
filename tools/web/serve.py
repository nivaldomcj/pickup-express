#!/usr/bin/env python3
"""The web build's development server (ROADMAP 10.7.2, docs/port/web.md).

Serves the site's folder (build-web/site) at /, the repo's scripted runs
(tools/native) at /scripts/, and installed game folders at /dev-game/<name>/,
each with a .files.json list for the page's ?dev=<name>. A game folder is the
player's own copy: this server is for this machine only (it listens on
127.0.0.1) and nothing it serves is published.

  python3 -I tools/web/serve.py [--port 8000] [--site build-web/site]
                                [--game <name>=<folder> ...]
"""
import argparse
import http.server
import json
import os
import posixpath
import sys
import urllib.parse

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))


def listing(folder):
    out = []
    for dirpath, dirnames, filenames in os.walk(folder):
        dirnames.sort()
        for f in sorted(filenames):
            full = os.path.join(dirpath, f)
            rel = os.path.relpath(full, folder).replace(os.sep, "/")
            out.append({"path": rel, "size": os.path.getsize(full)})
    return out


def make_handler(site, games):
    mounts = [("/scripts/", os.path.join(ROOT, "tools", "native"))]
    mounts += [(f"/dev-game/{n}/", d) for n, d in games.items()]

    class Handler(http.server.SimpleHTTPRequestHandler):
        extensions_map = {**http.server.SimpleHTTPRequestHandler.extensions_map,
                          ".wasm": "application/wasm", ".mjs": "text/javascript", ".js": "text/javascript"}

        def translate_path(self, path):
            path = urllib.parse.unquote(urllib.parse.urlsplit(path).path)
            base, rest = site, path
            for prefix, folder in mounts:
                if path.startswith(prefix):
                    base, rest = folder, path[len(prefix) - 1:]
                    break
            parts = [p for p in posixpath.normpath(rest).split("/") if p and p not in (".", "..")]
            return os.path.join(base, *parts)

        def do_GET(self):
            path = urllib.parse.unquote(urllib.parse.urlsplit(self.path).path)
            for name, folder in games.items():
                if path == f"/dev-game/{name}/.files.json":
                    body = json.dumps(listing(folder)).encode()
                    self.send_response(200)
                    self.send_header("Content-Type", "application/json")
                    self.send_header("Content-Length", str(len(body)))
                    self.end_headers()
                    self.wfile.write(body)
                    return
            return super().do_GET()

        def end_headers(self):
            self.send_header("Cache-Control", "no-store")
            super().end_headers()

        def log_message(self, fmt, *args):
            if os.environ.get("SERVE_LOG"):
                super().log_message(fmt, *args)

    return Handler


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--port", type=int, default=8000)
    ap.add_argument("--site", default=os.path.join(ROOT, "build-web", "site"))
    ap.add_argument("--game", action="append", default=[], help="<name>=<folder>")
    a = ap.parse_args()
    games = {}
    for g in a.game:
        name, _, folder = g.partition("=")
        if not name or not os.path.isdir(folder):
            sys.exit(f"--game {g}: not <name>=<folder>")
        games[name] = os.path.abspath(folder)
    class Server(http.server.ThreadingHTTPServer):
        request_queue_size = 256  # several pages fetching a game folder at once (the default 5 resets them)
        daemon_threads = True

    server = Server(("127.0.0.1", a.port), make_handler(os.path.abspath(a.site), games))
    print(f"serving {a.site} on http://127.0.0.1:{server.server_address[1]}/", flush=True)
    server.serve_forever()


if __name__ == "__main__":
    main()
