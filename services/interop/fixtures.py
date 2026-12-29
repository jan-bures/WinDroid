"""Generate isolated, synthetic files for manual Windows handler checks."""
import argparse
from email.message import EmailMessage
from email.policy import SMTP
from pathlib import Path

ADDRESS = "fixture@example.invalid"


def lines(*fields):
    return ("\r\n".join(fields) + "\r\n").encode("utf-8")


def generate(folder):
    # New folder only. Never walk a user library or load an address book.
    folder.mkdir(mode=0o700)
    card = lines("BEGIN:VCARD", "VERSION:4.0", "FN:Test Person", "N:Person;Test;;;",
                 f"EMAIL:{ADDRESS}", "END:VCARD")
    event = lines("BEGIN:VCALENDAR", "VERSION:2.0", "PRODID:-//WinDroid Lab//Offline//EN",
                  "BEGIN:VEVENT", "UID:offline-1@example.invalid", "DTSTAMP:20250101T000000Z",
                  "DTSTART:20300102T150000Z", "DTEND:20300102T153000Z",
                  "SUMMARY:Offline calendar check", "END:VEVENT", "END:VCALENDAR")
    message = EmailMessage(policy=SMTP)
    message["From"] = ADDRESS
    message["To"] = "recipient@example.invalid"
    message["Date"] = "Wed, 01 Jan 2025 00:00:00 +0000"
    message["Subject"] = "Offline mail check"
    message.set_content("Synthetic local message. Do not reply.")
    for name, data in (("person.vcf", card), ("event.ics", event), ("message.eml", message.as_bytes())):
        with (folder / name).open("xb") as output:
            output.write(data)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("new_folder", type=Path)
    generate(parser.parse_args().new_folder)
