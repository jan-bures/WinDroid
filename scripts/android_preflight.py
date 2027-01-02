#!/usr/bin/env python3
"""Check one explicitly selected, authorized Android test target. Read only."""
import argparse
import json
import subprocess
import sys

# No device enumeration, model, account, file listing, system changes or installs.
QUERY = "getprop ro.build.version.sdk; getprop ro.product.cpu.abi; uname -m; getconf PAGESIZE; df -k /data"
RECOMMENDED_BYTES = 5_000_000_000  # Upper end of the README estimate, not an installer guarantee.


def assess(output):
    lines = output.splitlines()
    if len(lines) != 6 or "1K-blocks" not in lines[4] or "Available" not in lines[4]:
        raise ValueError("Incomplete Android readings")
    sdk, abi, machine, pages = (line.strip() for line in lines[:4])
    disk = lines[5].split()
    if (len(disk) < 6 or not disk[4].endswith("%") or not abi or not machine
            or not all(value.isdecimal() for value in [sdk, pages, *disk[1:4]])):
        raise ValueError("Invalid Android readings")
    free = int(disk[3]) * 1024
    if free > int(disk[1]) * 1024 or int(pages) == 0 or int(sdk) == 0:
        raise ValueError("Inconsistent Android readings")
    issues = []
    if int(sdk) < 31:
        issues.append("Requires Android 12 or later")
    if abi != "arm64-v8a" or machine != "aarch64":
        issues.append("Native ARM64 not established")
    if int(pages) != 4096:
        issues.append("Requires 4096-byte pages")
    if free < RECOMMENDED_BYTES:
        issues.append("Below the recommended 5 GB free before import")
    return dict(api=int(sdk), primary_abi=abi, machine=machine, page_bytes=int(pages),
                free_bytes=free, issues=issues)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--serial", required=True, help="Explicit ADB target of the authorized test session")
    args = parser.parse_args()
    if not args.serial.strip():
        parser.error("Explicit target required")
    try:
        result = subprocess.run(["adb", "-s", args.serial, "shell", QUERY],
                                capture_output=True, text=True, timeout=30, check=True)
        report = assess(result.stdout)
    except (OSError, subprocess.SubprocessError, ValueError):
        print("Could not verify Android prerequisites. Check the selected session and ADB.", file=sys.stderr)
        return 2
    print(json.dumps(report, indent=2))
    return 1 if report["issues"] else 0


if __name__ == "__main__":
    sys.exit(main())
