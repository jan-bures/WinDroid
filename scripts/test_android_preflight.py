import contextlib
import io
import subprocess
import unittest
from unittest.mock import patch

from android_preflight import QUERY, assess, main

SAMPLE = """31
arm64-v8a
aarch64
4096
Filesystem 1K-blocks Used Available Use% Mounted on
/dev/block/dm-5 8000000 3000000 5000000 38% /data
"""


class Preflight(unittest.TestCase):
    def test_native_candidate(self):
        result = assess(SAMPLE.replace("\n", "\r\n"))
        self.assertEqual(result["issues"], [])
        self.assertEqual(result["free_bytes"], 5_120_000_000)

    def test_incompatible_or_low_space(self):
        for before, after in [("31", "30"), ("arm64-v8a", "x86_64"), ("aarch64", "x86_64"),
                              ("4096", "16384"), ("5000000", "1000000")]:
            with self.subTest(after=after):
                self.assertEqual(len(assess(SAMPLE.replace(before, after))["issues"]), 1)

    def test_missing_or_inconsistent(self):
        for data in ["", SAMPLE.replace("aarch64", ""), SAMPLE.replace("4096", "unknown"),
                     SAMPLE.replace("1K-blocks", "Size"), SAMPLE.replace("5000000", "9000000")]:
            with self.assertRaises(ValueError):
                assess(data)

    @patch("sys.argv", ["android_preflight.py", "--serial", "private-id"])
    @patch("android_preflight.subprocess.run")
    def test_explicit_target_and_private_errors(self, run):
        run.side_effect = subprocess.TimeoutExpired("private-id", 30)
        with contextlib.redirect_stderr(io.StringIO()) as err:
            self.assertEqual(main(), 2)
        self.assertNotIn("private-id", err.getvalue())
        run.assert_called_once_with(["adb", "-s", "private-id", "shell", QUERY],
                                    capture_output=True, text=True, timeout=30, check=True)


if __name__ == "__main__":
    unittest.main()
