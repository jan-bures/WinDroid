#!/usr/bin/env python3
"""Read-only, fail-closed preflight for replacing a WinDroid Lab APK.

Requires the *actual* APK from the installed build and its proposed replacement.
An older CI artifact with the same commit is not a substitute for the installed
APK. This deliberately does not support signing-lineage changes, split APKs,
or version downgrades. It never uses ADB or an installation command.
"""
import argparse
from dataclasses import dataclass
from pathlib import Path
import re
import subprocess
import sys
import unittest

PACKAGE = "io.github.janbures.windroid"
CERT = re.compile(r"^Signer #[0-9]+ certificate SHA-256 digest: ([0-9a-fA-F]{64})$", re.M)
PACKAGE_LINE = re.compile(r"^package: name='([^']+)' versionCode='([0-9]+)'(?: |$)", re.M)


@dataclass(frozen=True)
class Identity:
    package: str
    version_code: int
    certificate: str


def parse_identity(badging, verified_certs):
    packages = PACKAGE_LINE.findall(badging)
    certs = CERT.findall(verified_certs)
    if len(packages) != 1 or len(certs) != 1:
        raise ValueError("expected one package and exactly one verified signer")
    package, version = packages[0]
    if package != PACKAGE:
        raise ValueError("not a WinDroid Lab APK")
    version = int(version)
    if not 0 < version <= 2100000000:
        raise ValueError("unsupported Android version code")
    return Identity(package, version, certs[0].lower())


def compatible(installed, candidate, expected_cert=None):
    if expected_cert is not None and (not re.fullmatch("[0-9a-f]{64}", expected_cert)
                                     or candidate.certificate != expected_cert):
        raise ValueError("candidate does not match the pinned certificate")
    if installed.package != PACKAGE or candidate.package != PACKAGE:
        raise ValueError("package differs or is not WinDroid Lab")
    if installed.certificate != candidate.certificate:
        raise ValueError("signer differs: do not uninstall or replace installed Lab")
    if candidate.version_code <= installed.version_code:
        raise ValueError("candidate version code must increase")
    return True


def run_tool(tool, *args):
    return subprocess.run(
        [str(tool), *map(str, args)], check=True, capture_output=True,
        text=True, timeout=60,
    ).stdout


def identity(build_tools, apk):
    apk = apk.resolve(strict=True)
    if not apk.is_file():
        raise ValueError("APK must be a regular file")
    certs = run_tool(build_tools / "apksigner", "verify",
                     "--min-sdk-version", "31", "--print-certs", apk)
    badging = run_tool(build_tools / "aapt2", "dump", "badging", apk)
    return parse_identity(badging, certs)


class PreflightTests(unittest.TestCase):
    def make(self, version=16, fingerprint="a" * 64, package=PACKAGE):
        return parse_identity(
            f"package: name='{package}' versionCode='{version}' versionName='0.7.6'\n",
            f"Signer #1 certificate SHA-256 digest: {fingerprint}\n",
        )

    def test_same_signer_new_version(self):
        self.assertTrue(compatible(self.make(), self.make(17, "A" * 64)))

    def test_persistent_lab(self):
        pin = "a" * 64
        self.assertTrue(compatible(self.make(18), self.make(19), pin))
        with self.assertRaisesRegex(ValueError, "pinned"):
            compatible(self.make(18), self.make(19), "b" * 64)
        with self.assertRaisesRegex(ValueError, "package"):
            compatible(self.make(18), Identity("io.github.janbures.scaletrial", 19, pin), pin)

    def test_different_signer(self):
        with self.assertRaisesRegex(ValueError, "signer differs"):
            compatible(self.make(), self.make(17, "b" * 64))

    def test_unchanged_or_older_version(self):
        for version in (15, 16):
            with self.subTest(version=version), self.assertRaisesRegex(ValueError, "increase"):
                compatible(self.make(), self.make(version))

    def test_wrong_package(self):
        with self.assertRaisesRegex(ValueError, "WinDroid Lab"):
            self.make(package="run.w10m.app")

    def test_invalid_fingerprint_or_multiple_signers(self):
        badging = f"package: name='{PACKAGE}' versionCode='16' versionName='0.7.6'\n"
        for certs in ("", "Signer #1 certificate SHA-256 digest: invalid\n",
                      "Signer #1 certificate SHA-256 digest: " + "a" * 64 + "\n" +
                      "Signer #2 certificate SHA-256 digest: " + "b" * 64 + "\n"):
            with self.subTest(certs=certs), self.assertRaises(ValueError):
                parse_identity(badging, certs)

    def test_invalid_version_or_missing_package_metadata(self):
        for version in ("0", "2100000001", "unknown"):
            with self.subTest(version=version), self.assertRaises(ValueError):
                self.make(version)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build-tools", type=Path)
    parser.add_argument("--installed", type=Path)
    parser.add_argument("--candidate", type=Path)
    parser.add_argument("--expected-cert", help="Pinned lowercase certificate SHA-256")
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args()
    if args.self_test:
        return 0 if unittest.TextTestRunner(verbosity=2).run(
            unittest.defaultTestLoader.loadTestsFromTestCase(PreflightTests)).wasSuccessful() else 1
    if not all((args.build_tools, args.installed, args.candidate)):
        parser.error("--build-tools, --installed and --candidate are required")
    try:
        old = identity(args.build_tools, args.installed)
        new = identity(args.build_tools, args.candidate)
        compatible(old, new, args.expected_cert)
    except (ValueError, OSError, subprocess.SubprocessError) as error:
        print(f"REJECTED: {error}", file=sys.stderr)
        return 1
    print(f"Compatible metadata: {old.package}, {old.version_code} -> {new.version_code}, "
          f"signer SHA-256 {old.certificate}")
    print("Preflight only: still verify artifact provenance and test on a disposable install.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
