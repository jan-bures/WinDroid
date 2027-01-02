#!/usr/bin/env python3
"""Summarize WinDroid first-frame timing from a user-supplied log. No device access."""
import argparse
from datetime import datetime, timedelta
import json
import re
import statistics

MARKER = re.compile(r"\bW10M\.performance(?:\(\s*\d+\))?\s*:\s*first_frame_ms=([0-9]{1,12}) prepare_ms=([0-9]{1,12}) kernel_ms=([0-9]{1,12}) setup=(true|false)(?:\s|$)")


# Session.become logs state class changes, not progress ticks. Use only
# adjacent same-process transitions from one continuous threadtime capture.
STATE = re.compile(r"^([0-9-]{5} [0-9:.]{12})\s+(\d+)\s+\d+\s+I W10M\s*:\s*(.*)")
PHASES = {("COPY", "Limited"): "copy_exit_ms",
          ("COPY", "Starting"): "copy_exit_ms",
          ("Starting", "UNPACK"): "start_to_unpack_ms",
          ("UNPACK", "Starting"): "unpack_to_start_ms"}


def _state(line):
    match = STATE.match(line)
    if not match:
        return None
    try:
        stamp = datetime.strptime("2000-" + match[1], "%Y-%m-%d %H:%M:%S.%f")
    except ValueError:
        return None
    work = re.match(r"Unpacking\(work=(COPY|UNPACK),", match[3])
    return stamp, match[2], work[1] if work else match[3].strip()


def summarize(lines):
    groups = {False: [], True: []}
    phases = {key: [] for key in PHASES.values()}
    previous = None
    for line in lines:
        if line.startswith("---------"):
            previous = None
        if "W10M" in line and "W10M.performance" not in line:
            current = _state(line)
            if current and previous and current[1] == previous[1]:
                key = PHASES.get((previous[2], current[2]))
                elapsed = (current[0] - previous[0]) // timedelta(milliseconds=1)
                if key and 0 <= elapsed < 86400000:
                    phases[key].append(elapsed)
            previous = current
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
    result["android_transitions"] = {
        key: {"samples": len(values), "median": statistics.median(values) if values else None}
        for key, values in phases.items()
    }
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", help="A previously captured, sanitized WinDroid logcat text file")
    args = parser.parse_args()
    with open(args.log, encoding="utf-8", errors="replace") as stream:
        print(json.dumps(summarize(stream), indent=2))


if __name__ == "__main__":
    main()
