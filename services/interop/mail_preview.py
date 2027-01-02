"""Read one explicitly selected message's preview from an already authorized IMAP session.

No account discovery, network setup, credentials, message body, guest transport or persistence.
The caller owns a dedicated session and must dispose of it after use.
"""
from dataclasses import dataclass
from email import policy
from email.parser import BytesHeaderParser
import re
import unicodedata


@dataclass(frozen=True)
class Preview:
    subject: str
    sender: str
    date: str


_FETCH = re.compile(
    rb"[1-9][0-9]* \((?:UID ([0-9]+) )?BODY\[HEADER\.FIELDS \(([^)]+)\)\]"
    rb"<0> \{([0-9]{1,4})\}(?: UID ([0-9]+))?\)", re.I
)


def _number(value):
    if type(value) is not int or not 0 < value < 2**32:
        raise ValueError("invalid mailbox identifier")
    return str(value)


def _display(value):
    return "".join(c if unicodedata.category(c) not in ("Cc", "Cf", "Zl", "Zp") else " "
                   for c in str(value or ""))[:300]


def read_preview(session, *, uidvalidity, uid, consent=False):
    """Use RFC 3501 EXAMINE and BODY.PEEK. Never retry a stale UID in another mailbox."""
    if consent is not True:
        raise PermissionError("header preview requires explicit consent")
    validity = _number(uidvalidity)
    number = _number(uid)
    if session.state != "AUTH":
        raise ValueError("a dedicated authenticated session is required")
    status, _ = session.select("INBOX", readonly=True)
    if status != "OK" or session.response("UIDVALIDITY")[1] != [validity.encode("ascii")]:
        raise ValueError("INBOX unavailable or changed")
    status, rows = session.uid("FETCH", number, "(UID BODY.PEEK[HEADER.FIELDS (SUBJECT FROM DATE)]<0.8192>)")
    if status != "OK" or len(rows) != 2 or not isinstance(rows[0], tuple) or not isinstance(rows[1], bytes):
        raise ValueError("missing or ambiguous IMAP response")
    prefix, data = rows[0]
    # The UID may precede or follow the literal. Never accept another message's fields.
    match = _FETCH.fullmatch(prefix + rows[1])
    if not match or set(match[2].upper().split()) != {b"SUBJECT", b"FROM", b"DATE"}:
        raise ValueError("unexpected IMAP section")
    ids = [value for value in (match[1], match[4]) if value is not None]
    if ids != [number.encode("ascii")] or len(data) != int(match[3]) or len(data) > 8192:
        raise ValueError("mismatched header response")
    if not data.endswith(b"\r\n\r\n"):
        raise ValueError("incomplete header response")
    headers = BytesHeaderParser(policy=policy.default).parsebytes(data)
    if headers.defects or headers.get_payload() or any(name.lower() not in {"subject", "from", "date"}
                                                       for name in headers.keys()):
        raise ValueError("unexpected response fields")
    for name in ("Subject", "From", "Date"):
        if len(headers.get_all(name, [])) > 1:
            raise ValueError("duplicate header")
    return Preview(*(_display(headers[name]) for name in ("Subject", "From", "Date")))
