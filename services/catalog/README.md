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
