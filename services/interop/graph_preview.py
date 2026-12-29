"""Offline, one-item projection of Microsoft Graph v1.0 event and contact responses.

A future authorized caller must bind the approved ID to the same account and
selection. No token handling, network, address-book enumeration or file writes.
"""
from datetime import datetime, timezone
import re
import unicodedata
from uuid import uuid4


def _authorize(item, approved_id, consent):
    if consent is not True or not isinstance(approved_id, str) or not approved_id.strip():
        raise PermissionError("explicit approval for one item required")
    if not isinstance(item, dict) or item.get("id") != approved_id:
        raise PermissionError("selection changed")


def _text(value):
    if not isinstance(value, str) or not 1 <= len(value) <= 256 or not value.strip():
        raise ValueError("missing or oversized text")
    if any(unicodedata.category(c) in ("Cc", "Cf", "Cs", "Zl", "Zp") for c in value):
        raise ValueError("unsupported control or separator")
    return value.replace("\\", "\\\\").replace(",", "\\,").replace(";", "\\;")


def _encode(*fields):
    # RFC 5545 / RFC 6350 content lines. Fold at UTF-8 character boundaries.
    data = bytearray()
    for field in fields:
        width = 0
        for c in field:
            raw = c.encode("utf-8")
            if width + len(raw) > 75:
                data.extend(b"\r\n ")
                width = 1
            data.extend(raw)
            width += len(raw)
        data.extend(b"\r\n")
    return bytes(data)


def _utc(value):
    if not isinstance(value, dict) or value.get("timeZone") != "UTC":
        raise ValueError("UTC required")
    text = value.get("dateTime")
    if not isinstance(text, str) or not re.fullmatch(
            r"[0-9]{4}-[0-9]{2}-[0-9]{2}T[0-9]{2}:[0-9]{2}:[0-9]{2}(?:\.0{1,7})?", text):
        raise ValueError("whole-second Graph timestamp required")
    return datetime.fromisoformat(text[:19]).isoformat().replace("-", "").replace(":", "") + "Z"


def calendar_preview(item, *, approved_id, consent=False):
    """Project only a single non-recurring UTC appointment. Never create invitations."""
    _authorize(item, approved_id, consent)
    if (item.get("type") != "singleInstance" or item.get("isCancelled") is not False
            or item.get("isAllDay") is not False or item.get("recurrence") is not None):
        raise ValueError("unsupported event")
    start, end = _utc(item.get("start")), _utc(item.get("end"))
    if start >= end:
        raise ValueError("invalid event duration")
    return _encode("BEGIN:VCALENDAR", "VERSION:2.0", "PRODID:-//WinDroid Lab//Preview//EN",
                   "BEGIN:VEVENT", f"UID:{uuid4()}@example.invalid",
                   datetime.now(timezone.utc).strftime("DTSTAMP:%Y%m%dT%H%M%SZ"),
                   "DTSTART:" + start, "DTEND:" + end, "SUMMARY:" + _text(item.get("subject")),
                   "END:VEVENT", "END:VCALENDAR")


def contact_preview(item, *, approved_id, consent=False):
    """One display name and one simple ASCII mail address, with no implicit choice."""
    _authorize(item, approved_id, consent)
    addresses = item.get("emailAddresses")
    if not isinstance(addresses, list) or len(addresses) != 1 or not isinstance(addresses[0], dict):
        raise ValueError("exactly one address required")
    address = addresses[0].get("address")
    if not isinstance(address, str) or len(address) > 254 or not re.fullmatch(
            r"[A-Za-z0-9_+-]+(?:\.[A-Za-z0-9_+-]+)*@[A-Za-z0-9-]+(?:\.[A-Za-z0-9-]+)+", address):
        raise ValueError("unsupported address")
    return _encode("BEGIN:VCARD", "VERSION:4.0", "FN:" + _text(item.get("displayName")),
                   "EMAIL:" + address, "END:VCARD")
