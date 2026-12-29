"""Exercise the Java staging path against a live loopback catalog, without a guest."""
import hashlib
import http.client
import json
from pathlib import Path
import subprocess
import tempfile
import threading
import unittest
import zipfile

from catalog import Catalog, make_server

ROOT = Path(__file__).resolve().parents[2]
JAVA = ROOT / "app/src/main/java/run/w10m/app"


class CatalogImportTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        classes = tempfile.TemporaryDirectory()
        cls.addClassCleanup(classes.cleanup)
        cls.classes = classes.name
        subprocess.run(["javac", "-d", cls.classes, JAVA / "PackageImport.java",
                        JAVA / "CatalogDownload.java", ROOT / "app/tests/CatalogDownloadTest.java"],
                       check=True, timeout=30)

    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.cache = self.root / "cache"
        self.cache.mkdir()
        self.downloads = self.root / "drive/Data/Users/Public/Downloads"
        self.downloads.mkdir(parents=True)
        self.package = self.root / "Sample.appx"
        with zipfile.ZipFile(self.package, "w") as archive:
            archive.writestr("AppxManifest.xml", """<Package xmlns="urn:test">
                <Identity Name="Sample" Version="1.0.0.0" ProcessorArchitecture="arm64"/>
                <Dependencies><PackageDependency Name="Framework" MinVersion="2.0.0.0"/></Dependencies>
                </Package>""")
            archive.writestr("AppxBlockMap.xml", "<BlockMap/>")
        self.data = self.package.read_bytes()
        self.digest = hashlib.sha256(self.data).hexdigest()
        row = dict(id="sample", path=self.package.name, sha256=self.digest, title="Sample",
                   license="fixture", source="test", version="1.0.0.0", architecture="arm64",
                   distribution_authorized=True)
        index = self.root / "index.json"
        index.write_text(json.dumps({"schema": 1, "packages": [row]}))
        self.server = make_server(Catalog(self.root, index), 0)
        self.addCleanup(self.server.server_close)
        thread = threading.Thread(target=self.server.serve_forever, args=(0.05,), daemon=True)
        thread.start()
        self.addCleanup(thread.join, 3)
        self.addCleanup(self.server.shutdown)

    def run_client(self, ident="sample", digest=None, size=None):
        result = subprocess.run(["java", "-cp", self.classes, "run.w10m.app.CatalogDownloadTest",
                                 self.root, str(self.server.server_port), ident, self.package.name,
                                 str(size or len(self.data)), digest or self.digest],
                                capture_output=True, text=True, timeout=20)
        self.assertEqual(list(self.cache.iterdir()), [])
        return result

    def test_selected_package(self):
        conn = http.client.HTTPConnection("127.0.0.1", self.server.server_port, timeout=3)
        self.addCleanup(conn.close)
        conn.request("GET", "/v1/catalog")
        response = conn.getresponse()
        self.assertEqual(response.status, 200)
        row, = json.load(response)["packages"]
        self.assertEqual(row["sha256"], self.digest)
        result = self.run_client(row["id"], self.digest, row["size"])
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("Architecture: arm64", result.stdout)
        self.assertIn("Dependency: Framework · 2.0.0.0", result.stdout)
        self.assertEqual((self.downloads / self.package.name).read_bytes(), self.data)

    def test_unavailable_or_stale_selection(self):
        for args in (dict(ident="missing"), dict(digest="0" * 64), dict(size=len(self.data) + 1)):
            with self.subTest(args=args):
                self.assertIn("Catalog response does not match selection", self.run_client(**args).stderr)
        self.assertEqual(list(self.downloads.iterdir()), [])

    def test_valid_container_with_wrong_bytes(self):
        # Simulate a response whose length and digest headers still match the selection.
        data = bytearray(self.data)
        data[4] ^= 1  # ZIP version byte, leaves the manifest and block map intact
        def respond(handler):
            handler.send_response(200)
            handler.send_header("Content-Length", str(len(data)))
            handler.send_header("X-Content-SHA256", self.digest)
            handler.end_headers()
            handler.wfile.write(data)
        self.server.RequestHandlerClass.do_GET = respond
        self.assertIn("Package content does not match selection", self.run_client().stderr)
        self.assertEqual(list(self.downloads.iterdir()), [])


if __name__ == "__main__":
    unittest.main()
