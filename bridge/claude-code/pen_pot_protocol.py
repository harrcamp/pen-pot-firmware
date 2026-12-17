"""Pen Pot wire format v2 (see docs/PROTOCOL.md). Pure Python standard library.
SPDX-License-Identifier: MIT"""
import hashlib, hmac, json, os, struct

SERVICE_UUID    = "7e2a0001-5f1d-4c3a-9b6e-70656e706f74"   # ends in "penpot" in hex
REQUEST_UUID    = "7e2a0002-5f1d-4c3a-9b6e-70656e706f74"   # write: requests, cancels, pairing
VERDICT_UUID    = "7e2a0003-5f1d-4c3a-9b6e-70656e706f74"   # notify: verdicts, pairing replies
BUTTON_MAP_UUID = "7e2a0004-5f1d-4c3a-9b6e-70656e706f74"   # write: signed button map

VERSION = 2
MSG_REQUEST, MSG_CANCEL, MSG_VERDICT = 0x01, 0x02, 0x03
MSG_PAIR_START, MSG_PAIR_NONCE, MSG_PAIR_CONFIRM, MSG_PAIR_DONE, MSG_PAIR_FAIL = 0x10, 0x11, 0x12, 0x13, 0x14
TAG = 8
SOURCE_MAX, TITLE_MAX, DETAIL_MAX = 24, 40, 400
FLAG_CUT = 0x01
APPROVE, DENY = 1, 2
ALPHABET = "0123456789ABCDEFGHJKMNPQRSTVWXYZ"           # Crockford base32


def tag(key, label, *parts, n=TAG):
    h = hmac.new(key, label.encode(), hashlib.sha256)
    for p in parts:
        h.update(p)
    return h.digest()[:n]


def fit(text, limit):
    """(UTF-8 bytes cut to limit on a character boundary with an ellipsis, was_cut)."""
    text = " ".join(str(text).split())            # one line: newlines and runs of spaces collapse
    b = text.encode("utf-8")
    if len(b) <= limit:
        return b, False
    b = b[: limit - 3]
    while b and (b[-1] & 0xC0) == 0x80:           # don't end inside a multi-byte character
        b = b[:-1]
    if b and b[-1] >= 0xC0:
        b = b[:-1]
    return b + "…".encode("utf-8"), True


def encode_request(key, req_id, timeout_s, source, title, detail, nonce=None):
    """Signed REQUEST. If the detail had to be cut, the cup is told, and it will refuse to approve."""
    if not 0 <= req_id <= 0xFFFF or not 1 <= timeout_s <= 255:
        raise ValueError("id or timeout out of range")
    s, _ = fit(source, SOURCE_MAX)
    t, _ = fit(title, TITLE_MAX)
    d, cut = fit(detail, DETAIL_MAX)
    nonce = nonce if nonce is not None else os.urandom(8)
    body = struct.pack("<BBHBB", VERSION, MSG_REQUEST, req_id, FLAG_CUT if cut else 0, timeout_s) + nonce
    body += bytes([len(s)]) + s + bytes([len(t or b"?")]) + (t or b"?") + struct.pack("<H", len(d)) + d
    return body + tag(key, "req", body)


def encode_cancel(key, req_id):
    body = struct.pack("<BBH", VERSION, MSG_CANCEL, req_id)
    return body + tag(key, "can", body)


def decode_verdict(key, request_frame, frame):
    """APPROVE or DENY if frame is the cup's signed answer to exactly this request, else None."""
    if len(frame) != 5 + TAG or frame[0] != VERSION or frame[1] != MSG_VERDICT or frame[4] not in (APPROVE, DENY):
        return None
    if frame[2:4] != request_frame[2:4]:
        return None
    want = tag(key, "ver", hashlib.sha256(request_frame).digest(), frame[:5])
    return frame[4] if hmac.compare_digest(want, frame[5:]) else None


def encode_map(key, map9):
    body = bytes([VERSION, 0x20]) + bytes(map9)
    return body + tag(key, "map", body)


# ---------------- pairing ----------------

def normalize_code(text):
    """What you typed, as the cup shows it: spaces and dashes ignored, O->0, I/L->1."""
    t = "".join(ch for ch in text.upper() if ch.isalnum())
    t = t.translate(str.maketrans({"O": "0", "I": "1", "L": "1"}))
    if len(t) != 12 or any(ch not in ALPHABET for ch in t):
        raise ValueError("The code is 12 letters and numbers, as shown on the cup.")
    return t


def code_from_random(r8):
    v = int.from_bytes(r8, "big")
    out = ""
    for _ in range(12):
        out += ALPHABET[v & 31]
        v >>= 5
    return out


def derive_key(code, host_nonce, cup_nonce):
    return hmac.new(code.encode(), b"pen-pot pair v2" + host_nonce + cup_nonce, hashlib.sha256).digest()


def pair_start(host_nonce):
    return bytes([VERSION, MSG_PAIR_START]) + host_nonce


def pair_confirm(key, hn, cn):
    return bytes([VERSION, MSG_PAIR_CONFIRM]) + tag(key, "host", hn, cn, n=16)


def pair_done_ok(key, hn, cn, frame):
    return (len(frame) == 18 and frame[0] == VERSION and frame[1] == MSG_PAIR_DONE
            and hmac.compare_digest(frame[2:], tag(key, "cup", hn, cn, n=16)))


# ---------------- what to show ----------------

def describe(event):
    """(source, title, detail) for the screen, or None for requests the cup should not answer."""
    tool = event.get("tool_name", "")
    inp = event.get("tool_input") or {}
    if tool in ("AskUserQuestion", "ExitPlanMode"):   # questions and plans, not approvals: leave them on screen
        return None
    project = os.path.basename(str(event.get("cwd", "")).rstrip("/")) or "Claude Code"
    source = f"Claude · {project}"
    if tool in ("Bash", "PowerShell"):
        return source, "Run a command", inp.get("command", "")
    if tool in ("Edit", "MultiEdit"):
        return source, "Edit a file", _short_path(inp.get("file_path", ""))
    if tool == "Write":
        return source, "Write a file", _short_path(inp.get("file_path", ""))
    if tool == "NotebookEdit":
        return source, "Edit a notebook", _short_path(inp.get("notebook_path", ""))
    if tool == "WebFetch":
        return source, "Open a web page", inp.get("url", "")
    if tool == "WebSearch":
        return source, "Search the web", inp.get("query", "")
    if tool.startswith("mcp__"):
        parts = tool.split("__")
        server = parts[1] if len(parts) > 1 else "tool"
        name = parts[2] if len(parts) > 2 else tool
        return source, f"{server}: {name}".replace("_", " "), _compact(inp)
    return source, f"Use {tool}", _compact(inp)


def _short_path(p):
    home = os.path.expanduser("~")
    return "~" + p[len(home):] if home and p.startswith(home) else p


def _compact(obj):
    try:
        return json.dumps(obj, separators=(",", ":"), ensure_ascii=False)
    except (TypeError, ValueError):
        return str(obj)
