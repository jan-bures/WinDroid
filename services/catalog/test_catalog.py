import hashlib
import http.client
import json
from pathlib import Path
import tempfile
import threading
import unittest
from catalog import Catalog, make_server


class CatalogTest(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.library = self.root / "library"
        self.library.mkdir()
        self.data = b"synthetic package fixture, not an actual AppX"
        self.package = self.library / "fixture.appx"
        self.package.write_bytes(self.data)
        self.index = self.root / "index.json"
        self.row = {"id":"sample", "title":"Sample", "version":"1.0", "license":"synthetic fixture", "source":"local test",
                    "architecture":"arm64", "path":"fixture.appx", "sha256":hashlib.sha256(self.data).hexdigest(), "distribution_authorized":True}

    def catalog(self, rows=None):
        self.index.write_text(json.dumps({"schema":1,"packages":rows if rows is not None else [self.row]}))
        return Catalog(self.library, self.index)

    def test_metadata_and_exact_download(self):
        c = self.catalog()
        row = c.list()["packages"][0]
        self.assertNotIn("path", row); self.assertEqual(row["size"], len(self.data))
        record, stream = c.open_package("sample")
        with stream: self.assertEqual(stream.read(), self.data)
        self.assertEqual(record["sha256"], self.row["sha256"])

    def test_no_unapproved_or_mismatched_download(self):
        for override in ({"distribution_authorized":False}, {"sha256":"0"*64}, {"path":"../fixture.appx"}, {"id":"../sample"}):
            with self.subTest(override=override), self.assertRaises(ValueError):
                self.catalog([{**self.row, **override}])

    def test_symlink_and_duplicate_id(self):
        (self.library / "link.appx").symlink_to(self.package)
        with self.assertRaises(ValueError): self.catalog([{**self.row,"path":"link.appx"}])
        with self.assertRaises(ValueError): self.catalog([self.row,self.row])

    def test_dependencies_are_explicit(self):
        with self.assertRaises(ValueError): self.catalog([{**self.row,"dependencies":["absent"]}])
        with self.assertRaises(ValueError):
            self.catalog([{**self.row,"dependencies":["another"]}, {**self.row,"id":"another","dependencies":["sample"]}])
        c = self.catalog([self.row, {**self.row,"id":"another","dependencies":["sample"]}])
        self.assertEqual(c.list()["packages"][0]["dependencies"], ["sample"])

    def test_mutated_file_is_refused(self):
        c = self.catalog()
        self.package.write_bytes(b"not the indexed package")
        with self.assertRaises(ValueError): c.open_package("sample")

    def test_live_loopback_api(self):
        with make_server(self.catalog(), 0) as server:
            self.assertEqual(server.server_address[0], "127.0.0.1")
            thread = threading.Thread(target=server.serve_forever, daemon=True)
            thread.start()
            try:
                def request(method, path):
                    conn = http.client.HTTPConnection("127.0.0.1", server.server_port, timeout=3)
                    try:
                        conn.request(method, path)
                        response = conn.getresponse()
                        return response.status, dict(response.getheaders()), response.read()
                    finally: conn.close()
                status, _, data = request("GET", "/v1/catalog")
                self.assertEqual(status, 200); self.assertEqual(json.loads(data)["packages"][0]["id"], "sample")
                status, headers, data = request("GET", "/v1/packages/sample")
                self.assertEqual((status, data), (200, self.data)); self.assertEqual(headers["X-Content-SHA256"], self.row["sha256"])
                status, _, data = request("HEAD", "/v1/packages/sample")
                self.assertEqual((status, data), (200, b""))
                self.assertEqual(request("GET", "/v1/packages/../fixture.appx")[0],404)
                self.assertEqual(request("GET", "/v1/packages/missing")[0],404)
                self.assertEqual(request("POST", "/v1/catalog")[0],501)
                self.package.write_bytes(b"changed")
                self.assertEqual(request("GET", "/v1/packages/sample")[0],409)
            finally:
                server.shutdown(); thread.join(timeout=3)


if __name__ == "__main__": unittest.main()
