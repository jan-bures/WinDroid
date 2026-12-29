"""Run the offline export command and use its output in the Android Java importer."""
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
import zipfile

from catalog import Catalog

ROOT = Path(__file__).resolve().parents[2]
JAVA = ROOT / "app/src/main/java/run/w10m/app"


class OfflineTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.index = self.root / "index.json"
        self.output = self.root / "catalog.tsv"
        package = self.root / "Sample.appx"
        with zipfile.ZipFile(package, "w") as archive:
            archive.writestr("AppxManifest.xml", """<Package xmlns="urn:test">
                <Identity Name="Sample" Version="1.0.0.0" ProcessorArchitecture="arm64"/>
                </Package>""")
            archive.writestr("AppxBlockMap.xml", "<BlockMap/>")
        row = dict(id="sample", title="Sample 示例", architecture="arm64", path=package.name,
                   distribution_authorized=True, sha256=hashlib.sha256(package.read_bytes()).hexdigest(),
                   version="1.0.0.0", license="synthetic", source="private fixture")
        self.rows = [dict(row, dependencies=["framework"]), dict(row, id="framework", title="Base")]
        self.write_index()

    def write_index(self):
        self.index.write_text(json.dumps(dict(schema=1, packages=self.rows)))

    def test_export_to_import(self):
        subprocess.run([sys.executable, ROOT / "services/catalog/catalog.py", "--index", self.index,
                        "--library", self.root, "--export-local", self.output], check=True, timeout=5)
        data = self.output.read_text()
        for private in ("Sample.appx", "private fixture", "/v1/", str(self.root)):
            self.assertNotIn(private, data)
        with self.assertRaises(FileExistsError):
            Catalog(self.root, self.index).export_local(self.output)
        (self.root / "cache").mkdir()
        (self.root / "drive/Data/Users/Public").mkdir(parents=True)
        subprocess.run(["javac", "-d", self.root, JAVA / "PackageImport.java", JAVA / "LocalCatalog.java",
                        ROOT / "app/tests/LocalCatalogTest.java"], check=True, timeout=30)
        subprocess.run(["java", "-cp", self.root, "run.w10m.app.LocalCatalogTest", self.root],
                       check=True, timeout=15)

    def test_picker_fixtures(self):
        folder = self.root / "picker"
        subprocess.run([sys.executable, ROOT / "services/catalog/fixtures.py", folder], check=True, timeout=5)
        catalog = Catalog(folder, folder / "index.json")
        self.assertEqual(catalog.list()["packages"][0]["dependencies"], ["Kit"])
        self.assertEqual(len((folder / "Test.tsv").read_text().splitlines()), 3)
        for package in folder.glob("*.appx"):
            with zipfile.ZipFile(package) as archive:
                self.assertEqual(archive.namelist(), ["AppxManifest.xml", "AppxBlockMap.xml"])

    def test_invalid_export(self):
        for title in ("tab\there", "line\nbreak", "hidden\u202e"):
            self.rows[0]["title"] = title
            self.write_index()
            with self.assertRaises(ValueError):
                Catalog(self.root, self.index).export_local(self.output)
            self.assertFalse(self.output.exists())


if __name__ == "__main__":
    unittest.main()
