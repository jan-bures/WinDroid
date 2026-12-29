#!/usr/bin/env python3
"""Summarize WinDroid first-frame timing from a user-supplied log. No device access."""
import argparse
import json
import re
import statistics

MARKER = re.compile(r"W10M\.performance.*?first_frame_ms=(\d+) prepare_ms=(\d+) kernel_ms=(\d+) setup=(true|false)(?:\s|$)")


def summarize(lines):
    groups = {False: [], True: []}
    for line in lines:
        match = MARKER.search(line)
        if not match:
            continue
        total, prep, kernel = map(int, match.groups()[:3])
        if total != prep + kernel:
            continue
        groups[match[4] == "true"].append((total, prep, kernel))
    result = {}
    for setup, rows in groups.items():
        fields = {}
        for i, key in enumerate(("first_frame_ms", "prepare_ms", "kernel_ms")):
            values = [row[i] for row in rows]
            fields[key] = {"min": min(values), "median": statistics.median(values), "max": max(values)} if values else None
        result["setup" if setup else "ordinary"] = {"samples": len(rows), **fields}
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", help="A previously captured, sanitized WinDroid logcat text file")
    args = parser.parse_args()
    with open(args.log, encoding="utf-8", errors="replace") as stream:
        print(json.dumps(summarize(stream), indent=2))


if __name__ == "__main__":
    main()
