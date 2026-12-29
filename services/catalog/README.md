# WinDroid local catalog service

A small stdlib-only prototype for a replacement Store backend. It is intentionally not an emulator of Microsoft's retired Store protocol. The client-adapter goal is to preserve the original Store UI if an interoperable, authorized integration becomes available. Otherwise, a minimal catalog UI can use this same contract. The native Store has not yet been connected to this service.

## Run with your own authorized package library

Use a directory containing files you are authorized to distribute in this local test. No files are bundled or downloaded automatically. Create a JSON index next to the library:

```json
{
  "schema": 1,
  "packages": [
    {
      "id": "example-app",
      "title": "Example App",
      "version": "1.0.0.0",
      "architecture": "arm64",
      "license": "Your verified license terms",
      "source": "Original publisher or authorized local copy",
      "distribution_authorized": true,
      "path": "example.appx",
      "sha256": "replace with the file's actual SHA-256 digest",
      "dependencies": []
    }
  ]
}
```

The boolean is the operator's declaration, not a license grant or certificate verification. Path, digest, size, and explicit dependency IDs are verified on startup; package content is not executed, extracted, modified, signed or licensed by the service.

```sh
python3 services/catalog/catalog.py --library /path/to/authorized-packages --index /path/to/index.json
python3 services/catalog/test_catalog.py
```

- `GET /v1/catalog`: sorted JSON entries with version, architecture, provenance, dependency IDs, bytes, digest and relative download route. No filesystem paths.
- `GET /v1/packages/{id}`: returns the indexed package unchanged, with length and SHA-256 header. Unknown IDs and changed files fail closed.
- `HEAD` supports both routes. There are no upload, credential, license-activation, or remote-forwarding endpoints.

The prototype binds only to 127.0.0.1. Do not expose it on a LAN or publish a catalog containing private packages. An eventual remote service requires a reviewed authenticated HTTPS deployment; the client must verify the digest from the trusted catalog before staging an install. Actual Windows package compatibility and signature checks remain the guest's responsibility. The operator should keep the source directory immutable while serving.

Tests build synthetic local files and exercise real HTTP requests over loopback, declared provenance, digest mismatches, dependency validation, rejected paths and changed packages. No proprietary package was tested, and no server was deployed externally.

## Host integration check

Run `python3 services/catalog/test_import.py` from the checkout with Python 3 and JDK 21 on PATH. This starts an ephemeral loopback server and compiles the Java download adapter alongside the Android package importer. A test client compares the listed digest with an independent fixture pin, previews manifest metadata and places the intact ZIP on a temporary mock drive. The suite also checks cleanup on missing packages, stale pins, wrong lengths and altered content.

`CatalogDownload.stage` takes an explicit ID, destination filename, byte count and trusted digest. It contacts only the local IPv4 loopback service, without redirects or proxies. The caller must supply a trusted pin independently of the HTTP response and close the returned staging handle. The catalog does not yet supply a trusted filename or a signed index. No Android UI invokes the adapter, no network policy changes are required for host tests and no Store integration is implied.

## Offline Android picker

With the same authorized index and library as above, create a new file locally.

```sh
python3 services/catalog/catalog.py --library /path/to/authorized-packages --index /path/to/index.json --export-local catalog.tsv
```

This mode exits without starting a server. It validates the library and exports UTF-8 text with a
`WinDroid-Lab-1` header and seven tab-separated columns per row (ID, title, version, architecture,
byte count, lowercase SHA-256, comma-separated dependency IDs or `-`). Keep this file private.
Titles and IDs can reveal what you have. The export omits paths, download routes, licenses and source
fields. Confirm distribution rights and provenance before export and obtain the index independently
from a trusted operator. It is unsigned and a matching file hash alone does not authenticate the publisher.

Open WinDroid Lab settings, even before initial Windows setup. Choose **Open local
catalog**, select the exported file, select an entry and check its details. Pick its package separately.
The picker requests local files and grants no folder access. The app verifies size and SHA-256 before
reading the manifest or moving anything into Windows Downloads. If selection state is lost, select the
catalog again. Review is available without a drive. Entries are listed prerequisites first. The selection dialog
shows up to 30 transitive prerequisite IDs in import order, dropping duplicates shared across branches.
Cycles and missing or duplicate dependencies are rejected. The order uses the catalog declarations,
which may differ from the actual manifest. No dependency is automatically installed or fetched.

The review warns about x86/x64, missing Mobile or Universal targets, minimum builds above 15254,
and uninspected bundle members. A lack of warnings does not imply compatibility. Close the preview
to discard the temporary file. After initial setup, shut down Windows and explicitly confirm **Copy to
Downloads** to place one reviewed package. Windows still handles trust and installation.
The HTTP adapter above is only exercised by host tests. Android never starts or queries the service.

Run `python3 services/catalog/test_local.py` to exercise export and Java import with synthetic data.

## Reproduce the Android 12 picker test

Run `python3 services/catalog/fixtures.py /tmp/new-picker-test` on the test host and copy only
`Test.tsv`, `Kit.appx` and `Demo.appx` into Downloads on a disposable test AVD. The packages
contain two XML files each and no executable content. Do not install them.

1. Open WinDroid Lab Settings on an empty drive. Choose **Open local catalog** and select `Test.tsv`.
2. Confirm Kit appears before Demo. Choose Demo. Its prerequisite should be Kit.
3. Choose **Review app package** and select `Demo.appx`. Expect a digest match, the x64 and
   newer-build warnings and a read-only preview. Copy must be unavailable.
4. Dismiss the preview. Repeat with Demo selected but choose `Kit.appx` in the file picker.
   Expect rejection. Test **Review app package** directly with `Kit.appx` to exercise unpinned review.

Desktop Java can support filesystem queries that throw on Android. Exercise the actual picker on
API 31 whenever changing the storage path.
