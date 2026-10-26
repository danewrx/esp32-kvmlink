#!/usr/bin/env python3
"""Serve the local catalogue for firmware download testing."""
import argparse
import json
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import unquote, urlsplit

import build as catalog_builder

TYPES = {".json": "application/json", ".jpg": "image/jpeg", ".png": "image/png"}


class CatalogueServer(ThreadingHTTPServer):
    daemon_threads = True

    def __init__(self, address, directory=catalog_builder.CATALOG):
        self.directory = Path(directory).resolve()
        catalog_builder.build(catalog=self.directory)
        super().__init__(address, CatalogueHandler)


class CatalogueHandler(BaseHTTPRequestHandler):
    def send(self, status, body, content_type="application/json"):
        self.send_response(status)
        self.send_header("Content-Type", content_type)
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.send_header("X-Content-Type-Options", "nosniff")
        self.send_header("Content-Security-Policy", "default-src 'none'; frame-ancestors 'none'")
        self.end_headers()
        if self.command != "HEAD":
            self.wfile.write(body)

    def error(self, status, message):
        self.send(status, json.dumps({"error": "catalogue request failed", "message": message}).encode())

    def serve(self):
        path = unquote(urlsplit(self.path).path)
        if path in ("/", "/index.json"):
            try:
                index = catalog_builder.build(catalog=self.server.directory)
            except (ValueError, KeyError, TypeError, OSError) as error:
                self.error(503, "Catalogue validation failed: " + str(error))
                return
            self.send(200, index.encode())
            return

        relative = Path(path.lstrip("/"))
        if ".." in relative.parts or any(part.startswith(".") for part in relative.parts):
            self.error(404, "Not found.")
            return
        asset = (self.server.directory / relative).resolve()
        if not asset.is_relative_to(self.server.directory) or asset.suffix not in TYPES or not asset.is_file():
            self.error(404, "Not found.")
            return
        try:
            body = asset.read_bytes()
        except OSError:
            self.error(404, "Not found.")
            return
        self.send(200, body, TYPES[asset.suffix])

    do_GET = do_HEAD = serve


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--host", default="127.0.0.1", help="bind address; use 0.0.0.0 for LAN access")
    parser.add_argument("--port", type=int, default=8081)
    parser.add_argument("--directory", type=Path, default=catalog_builder.CATALOG)
    args = parser.parse_args()
    try:
        server = CatalogueServer((args.host, args.port), args.directory)
    except (OSError, ValueError, KeyError, TypeError) as error:
        parser.exit(1, f"catalogue server: {error}\n")
    host, port = server.server_address[:2]
    browser_host = "127.0.0.1" if host == "0.0.0.0" else host
    print(f"Catalogue: http://{browser_host}:{port}/index.json", flush=True)
    print(f"Serving {server.directory} on {host}:{port}; edits are available immediately.", flush=True)
    if host == "0.0.0.0":
        print(f"For the board, use http://<this computer's LAN IP>:{port}/ as KVM_CATALOG_URL.", flush=True)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        server.server_close()


if __name__ == "__main__":
    main()
