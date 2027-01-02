"""Create a disposable, non-installable Android picker test set. No Windows files."""
import argparse
import hashlib
import json
from pathlib import Path
import zipfile

from catalog import Catalog


def generate(folder):
    folder.mkdir(mode=0o700)
    rows = []
    for name, arch, dependencies in [("Kit", "arm64", []), ("Demo", "x64", ["Kit"])]:
        path = folder / f"{name}.appx"
        dependency = '<PackageDependency Name="Kit" MinVersion="1.0.0.0"/>' if dependencies else ""
        minimum = "10.0.19041.0" if dependencies else "10.0.15254.0"
        with zipfile.ZipFile(path, "x") as archive:
            archive.writestr("AppxManifest.xml", f"""<Package xmlns="urn:test">
                <Identity Name="{name}" Version="1.0.0.0" ProcessorArchitecture="{arch}"/>
                <Dependencies><TargetDeviceFamily Name="Windows.Universal" MinVersion="{minimum}"/>
                {dependency}</Dependencies></Package>""")
            archive.writestr("AppxBlockMap.xml", "<BlockMap/>")
        rows.append(dict(id=name, title=name, architecture=arch, version="1.0.0.0",
                         path=path.name, sha256=hashlib.sha256(path.read_bytes()).hexdigest(),
                         distribution_authorized=True, license="synthetic fixture", source="local test",
                         dependencies=dependencies))
    index = folder / "index.json"
    index.write_text(json.dumps(dict(schema=1, packages=rows)), encoding="utf-8")
    Catalog(folder, index).export_local(folder / "Test.tsv")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("new_folder", type=Path)
    generate(parser.parse_args().new_folder)
