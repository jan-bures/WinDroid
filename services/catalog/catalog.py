#!/usr/bin/env python3
"""Local, read-only replacement catalog over explicitly licensed offline packages.

This is the WinDroid-owned service contract, not the legacy Microsoft Store wire protocol.
It does not fetch remote archives, impersonate servers, or validate Windows activation.
"""
import argparse
import hashlib
import json
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import re
import stat
import unicodedata
from urllib.parse import urlsplit

_ID = re.compile(r"[a-zA-Z0-9][a-zA-Z0-9._-]{0,95}\Z")
_EXTENSIONS = {".appx", ".appxbundle", ".msix", ".msixbundle"}
_MAX_PACKAGE = 2 << 30
_MAX_INDEX = 1 << 20


def required_text(row, key):
    value = row.get(key)
    if not isinstance(value, str) or not value.strip() or len(value) > 500:
        raise ValueError(f"missing or invalid {key}")
    return value.strip()


def _hash(stream):
    digest = hashlib.sha256()
    while chunk := stream.read(1024 * 1024):
        digest.update(chunk)
    return digest.hexdigest()


def _package_path(root, filename):
    relative = Path(filename)
    if relative.is_absolute() or not relative.parts or any(p in ("..", ".") for p in relative.parts):
        raise ValueError("package path must be relative to the configured library")
    path = root
    for part in relative.parts:
        path = path / part
        if path.is_symlink():
            raise ValueError("symbolic links are not catalog packages")
    if path.suffix.lower() not in _EXTENSIONS or not path.is_file():
        raise ValueError("package must be a regular recognized container")
    return path


class Catalog:
    def __init__(self, library, index):
        self.root = Path(library).resolve(strict=True)
        if not self.root.is_dir():
            raise ValueError("library must be a directory")
        with open(index, "rb") as stream:
            raw = stream.read(_MAX_INDEX + 1)
        if len(raw) > _MAX_INDEX:
            raise ValueError("catalog index is too large")
        document = json.loads(raw)
        if not isinstance(document, dict) or document.get("schema") != 1 or not isinstance(document.get("packages"), list):
            raise ValueError("unsupported catalog schema")
        if len(document["packages"]) > 4096:
            raise ValueError("too many catalog packages")
        self.entries = {}
        for row in document["packages"]:
            if not isinstance(row, dict):
                raise ValueError("invalid catalog row")
            ident = required_text(row, "id")
            if not _ID.fullmatch(ident) or ident in self.entries:
                raise ValueError("invalid or duplicate catalog ID")
            # Explicit operator authorization to serve these files, not a license grant from our software.
            if row.get("distribution_authorized") is not True:
                raise ValueError("package has no affirmative distribution authorization")
            relative = required_text(row, "path")
            path = _package_path(self.root, relative)
            before = path.stat()
            if not 0 < before.st_size <= _MAX_PACKAGE:
                raise ValueError("package size outside catalog limit")
            with path.open("rb") as stream:
                digest = _hash(stream)
            after = path.stat()
            if (before.st_size, before.st_mtime_ns) != (after.st_size, after.st_mtime_ns):
                raise ValueError("package changed during indexing")
            declared = required_text(row, "sha256").lower()
            if digest != declared:
                raise ValueError("package digest doesn't match index")
            deps = row.get("dependencies", [])
            if not isinstance(deps, list) or not all(isinstance(d, str) and _ID.fullmatch(d) for d in deps):
                raise ValueError("invalid dependencies")
            if len(set(deps)) != len(deps):
                raise ValueError("duplicate dependency")
            record = {
                "id": ident, "title": required_text(row, "title"), "version": required_text(row, "version"),
                "license": required_text(row, "license"), "source": required_text(row, "source"),
                "architecture": required_text(row, "architecture"), "size": after.st_size,
                "sha256": digest, "dependencies": deps, "download": f"/v1/packages/{ident}",
            }
            self.entries[ident] = (record, relative, after.st_mtime_ns)
        for record, _, _ in self.entries.values():
            if record["id"] in record["dependencies"] or not all(d in self.entries for d in record["dependencies"]):
                raise ValueError("missing or self-referential catalog dependency")
        # Topological elimination without recursion: reject cycles as well as missing dependencies.
        pending = {key: set(entry[0]["dependencies"]) for key, entry in self.entries.items()}
        done = set()
        while pending:
            ready = {key for key, deps in pending.items() if deps <= done}
            if not ready:
                raise ValueError("cyclic catalog dependencies")
            done.update(ready)
            for key in ready:
                del pending[key]

    def list(self):
        return {"schema": 1, "packages": [self.entries[k][0] for k in sorted(self.entries)]}

    def export_local(self, output):
        """Export a minimal picker index without library paths or network routes."""
        lines = ["WinDroid-Lab-1"]
        for row in self.list()["packages"]:
            fields = [row["id"], row["title"], row["version"], row["architecture"],
                      str(row["size"]), row["sha256"], ",".join(row["dependencies"]) or "-"]
            for value in fields:
                if len(value.encode("utf-16-le")) > 1000 or any(
                        unicodedata.category(c) in ("Cc", "Cf", "Zl", "Zp") for c in value):
                    raise ValueError("invalid offline catalog field")
            lines.append("\t".join(fields))
        data = ("\n".join(lines) + "\n").encode()
        if len(lines) == 1 or len(data) > _MAX_INDEX:
            raise ValueError("offline catalog is empty or too large")
        with open(output, "xb") as stream:
            stream.write(data)

    def open_package(self, ident):
        record, relative, mtime = self.entries[ident]
        path = _package_path(self.root, relative)
        stream = path.open("rb")
        try:
            # Changes require re-indexing. Verify declared content from this descriptor before serving.
            import os
            st = os.fstat(stream.fileno())
            if not stat.S_ISREG(st.st_mode) or st.st_size != record["size"] or st.st_mtime_ns != mtime or _hash(stream) != record["sha256"]:
                raise ValueError("catalog package changed; re-index required")
            stream.seek(0)
            return record, stream
        except BaseException:
            stream.close()
            raise


def handler_for(catalog):
    class Handler(BaseHTTPRequestHandler):
        def log_message(self, _format, *args):
            # No request paths, titles, package names, or credentials in logs.
            pass

        def reply(self, body, status=200, head=False):
            data = json.dumps(body, separators=(",", ":")).encode("utf-8")
            self.send_response(status)
            self.send_header("Content-Type", "application/json; charset=utf-8")
            self.send_header("Content-Length", str(len(data)))
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            if not head:
                self.wfile.write(data)

        def do_GET(self):
            self.serve(head=False)

        def do_HEAD(self):
            self.serve(head=True)

        def serve(self, head):
            parsed = urlsplit(self.path)
            if parsed.query or parsed.fragment or parsed.netloc or parsed.scheme:
                self.reply({"error": "unsupported request"}, 400, head)
                return
            if parsed.path == "/v1/catalog":
                self.reply(catalog.list(), head=head)
                return
            prefix = "/v1/packages/"
            ident = parsed.path[len(prefix):] if parsed.path.startswith(prefix) else ""
            if not _ID.fullmatch(ident) or ident not in catalog.entries:
                self.reply({"error": "not found"}, 404, head)
                return
            try:
                record, package = catalog.open_package(ident)
            except (OSError, ValueError):
                self.reply({"error": "catalog package unavailable; re-index required"}, 409, head)
                return
            with package:
                self.send_response(200)
                self.send_header("Content-Type", "application/octet-stream")
                self.send_header("Content-Length", str(record["size"]))
                self.send_header("X-Content-SHA256", record["sha256"])
                self.send_header("Cache-Control", "no-store")
                self.end_headers()
                if not head:
                    remaining = record["size"]
                    while remaining and (chunk := package.read(min(remaining, 1024 * 1024))):
                        self.wfile.write(chunk)
                        remaining -= len(chunk)

    return Handler


def make_server(catalog, port=8765):
    # Deliberately loopback-only. A remote deployment requires explicit authentication and TLS design.
    return ThreadingHTTPServer(("127.0.0.1", port), handler_for(catalog))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--library", required=True, help="directory of files the operator is authorized to serve")
    parser.add_argument("--index", required=True, help="operator-supplied catalog JSON")
    parser.add_argument("--port", type=int, default=8765)
    parser.add_argument("--export-local", metavar="FILE", help="write a new offline Android index and exit")
    args = parser.parse_args()
    if args.export_local:
        Catalog(args.library, args.index).export_local(args.export_local)
        return
    with make_server(Catalog(args.library, args.index), args.port) as server:
        print(f"WinDroid local catalog: http://127.0.0.1:{server.server_port}/v1/catalog", flush=True)
        server.serve_forever()


if __name__ == "__main__":
    main()
