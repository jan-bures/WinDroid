import unittest
from graph_preview import calendar_preview, contact_preview

EVENT = dict(id="private-id", subject="Trip, 東京;" * 13, type="singleInstance",
             isCancelled=False, isAllDay=False, body="private-body", attendees=["private-name"],
             start=dict(dateTime="2030-01-02T15:00:00.0000000", timeZone="UTC"),
             end=dict(dateTime="2030-01-02T15:30:00", timeZone="UTC"))
CARD = dict(id="private-id", displayName="A;B", mobilePhone="private-phone",
            emailAddresses=[dict(address="one@example.invalid", name="private-name")])
APPROVED = dict(approved_id="private-id", consent=True)


class Projection(unittest.TestCase):
    def test_scope(self):
        for fn, item in ((calendar_preview, EVENT), (contact_preview, CARD)):
            with self.assertRaises(PermissionError):
                fn(item, approved_id="private-id")
            with self.assertRaises(PermissionError):
                fn(item, approved_id="other", consent=True)
            data = fn(item, **APPROVED)
            self.assertNotIn(b"private", data)
            for line in data.split(b"\r\n"):
                self.assertLessEqual(len(line), 75)
                line.decode("utf-8")

    def test_event(self):
        event = calendar_preview(EVENT, **APPROVED).replace(b"\r\n ", b"").decode()
        self.assertIn("SUMMARY:" + "Trip\\, 東京\\;" * 13 + "\r\n", event)
        self.assertIn("DTSTART:20300102T150000Z\r\nDTEND:20300102T153000Z", event)
        for change in [dict(isAllDay=True), dict(isCancelled=True), dict(type="occurrence"),
                       dict(end=EVENT["start"]), dict(subject="a\r\nATTACH:x"),
                       dict(start=dict(EVENT["start"], timeZone="Pacific Standard Time"))]:
            with self.assertRaises(ValueError):
                calendar_preview({**EVENT, **change}, **APPROVED)

    def test_contact(self):
        self.assertEqual(contact_preview(CARD, **APPROVED),
                         b"BEGIN:VCARD\r\nVERSION:4.0\r\nFN:A\\;B\r\nEMAIL:one@example.invalid\r\nEND:VCARD\r\n")
        for change in [dict(displayName="a\nTEL:123"), dict(emailAddresses=CARD["emailAddresses"]*2),
                       dict(emailAddresses=[dict(address="a@example.invalid\nURL:x")])]:
            with self.assertRaises(ValueError):
                contact_preview({**CARD, **change}, **APPROVED)


if __name__ == "__main__":
    unittest.main()
