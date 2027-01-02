"""Real imaplib wire parsing over a private socket pair with no network listener."""
import imaplib
import socket
import threading
import unittest

from mail_preview import read_preview


class TestSession(imaplib.IMAP4):
    def open(self, host="", port=0, timeout=None):
        self.sock = host
        self.file = self.sock.makefile("rb")


class PreviewTest(unittest.TestCase):
    def session(self, *, returned=7, data=b"Subject: Test\r\nFrom: test@example.invalid\r\n\r\n"):
        local, peer = socket.socketpair()
        local.settimeout(4)
        peer.settimeout(4)
        self.commands = []

        def serve():
            with peer, peer.makefile("rb") as stream:
                peer.sendall(b"* PREAUTH synthetic fixture\r\n")
                for line in stream:
                    tag, cmd = line.rstrip().split(b" ", 1)
                    self.commands.append(cmd)
                    if cmd == b"CAPABILITY":
                        reply = b"* CAPABILITY IMAP4rev1\r\n"
                    elif cmd == b"EXAMINE INBOX":
                        reply = b"* 1 EXISTS\r\n* OK [UIDVALIDITY 42] current\r\n"
                    elif cmd == b"UID FETCH 7 (UID BODY.PEEK[HEADER.FIELDS (SUBJECT FROM DATE)]<0.8192>)":
                        reply = (b"* 1 FETCH (UID %d BODY[HEADER.FIELDS (SUBJECT FROM DATE)]<0> {%d}\r\n"
                                 % (returned, len(data))) + data + b")\r\n"
                    else:
                        peer.sendall(tag + b" BAD unexpected command\r\n")
                        return
                    peer.sendall(reply + tag + b" OK complete\r\n")

        worker = threading.Thread(target=serve, daemon=True)
        worker.start()
        self.addCleanup(worker.join, 5)
        client = TestSession(local)
        self.addCleanup(client.shutdown)
        return client

    def test_header_only(self):
        result = read_preview(self.session(), uidvalidity=42, uid=7, consent=True)
        self.assertEqual((result.subject, result.sender, result.date), ("Test", "test@example.invalid", ""))
        self.assertEqual(len(self.commands), 3)

    def test_no_consent_or_stale_selection(self):
        client = self.session()
        with self.assertRaises(PermissionError):
            read_preview(client, uidvalidity=42, uid=7)
        with self.assertRaises(ValueError):
            read_preview(client, uidvalidity=42, uid="1:*", consent=True)
        self.assertEqual(self.commands, [b"CAPABILITY"])
        with self.assertRaises(ValueError):
            read_preview(client, uidvalidity=41, uid=7, consent=True)
        self.assertEqual(self.commands[-1], b"EXAMINE INBOX")

    def test_wrong_uid_extra_or_partial_data(self):
        for args in (dict(returned=8), dict(data=b"Subject: partial"),
                     dict(data=b"Bcc: other@example.invalid\r\n\r\n"),
                     dict(data=b"Subject: a\r\nSubject: b\r\n\r\n"),
                     dict(data=b"Subject: a\r\n\r\nBody\r\n\r\n")):
            with self.subTest(args=args), self.assertRaises(ValueError):
                read_preview(self.session(**args), uidvalidity=42, uid=7, consent=True)


if __name__ == "__main__":
    unittest.main()
