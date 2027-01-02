"""Generate isolated, synthetic files for manual Windows handler checks."""
import argparse
from email.message import EmailMessage
from email.policy import SMTP
from pathlib import Path

from graph_preview import calendar_preview, contact_preview

ADDRESS = "fixture@example.invalid"


def generate(folder):
    # New folder only. Never walk a user library or load an address book.
    folder.mkdir(mode=0o700)
    card = contact_preview({
        "id": "test-contact", "displayName": "Test Person", "emailAddresses": [{"address": ADDRESS}]
    }, approved_id="test-contact", consent=True)
    event = calendar_preview({
        "id": "test-event", "type": "singleInstance", "isAllDay": False, "isCancelled": False,
        "subject": "Offline calendar check",
        "start": {"dateTime": "2030-01-02T15:00:00.0000000", "timeZone": "UTC"},
        "end": {"dateTime": "2030-01-02T15:30:00.0000000", "timeZone": "UTC"},
    }, approved_id="test-event", consent=True)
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
