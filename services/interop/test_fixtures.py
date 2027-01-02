from datetime import datetime, timedelta
from email import policy
from email.parser import BytesParser
from pathlib import Path
import tempfile
import unittest

from fixtures import generate


class HandoffTest(unittest.TestCase):
    def test_offline_files(self):
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp) / "test"
            generate(folder)
            with self.assertRaises(FileExistsError):
                generate(folder)
            data = {file.name: file.read_bytes() for file in folder.iterdir()}
            self.assertEqual(set(data), {"message.eml", "person.vcf", "event.ics"})
            for blob in data.values():
                self.assertTrue(blob.endswith(b"\r\n"))
                self.assertNotIn(b"\n", blob.replace(b"\r\n", b""))
                self.assertNotIn(b"://", blob)
            mail = BytesParser(policy=policy.default).parsebytes(data["message.eml"])
            self.assertFalse(mail.defects)
            self.assertEqual(mail.get_content_type(), "text/plain")
            self.assertEqual(mail["From"].addresses[0].domain, "example.invalid")
            self.assertIn(f"EMAIL:{mail['From']}".encode(), data["person.vcf"].splitlines())
            self.assertTrue(data["person.vcf"].startswith(b"BEGIN:VCARD\r\nVERSION:4.0\r\n"))
            event = data["event.ics"].decode().splitlines()
            self.assertEqual(event[-2:], ["END:VEVENT", "END:VCALENDAR"])
            fields = dict(line.split(":", 1) for line in event)
            self.assertTrue({"ATTENDEE", "ORGANIZER", "METHOD", "URL", "ATTACH"}.isdisjoint(fields))
            start, end = (datetime.strptime(fields[key], "%Y%m%dT%H%M%SZ") for key in ("DTSTART", "DTEND"))
            self.assertEqual(end - start, timedelta(minutes=30))


if __name__ == "__main__":
    unittest.main()
