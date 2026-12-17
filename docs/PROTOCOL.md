# Pen Pot Bluetooth protocol (v2)

The cup is a Bluetooth LE peripheral with one custom GATT service. Trust doesn't rest on
Bluetooth: every message is signed with a key that only your computer and your cup hold.

| What | UUID | Properties |
| --- | --- | --- |
| Service | `7e2a0001-5f1d-4c3a-9b6e-70656e706f74` | advertised, so a computer can find the cup |
| REQUEST | `7e2a0002-…` | write with response: requests, cancels, pairing |
| VERDICT | `7e2a0003-…` | notify: verdicts, pairing replies |
| BUTTON_MAP | `7e2a0004-…` | write: a signed button map |
| SETTINGS | `7e2a0005-…` | write: clock, location, pen models (v3) |

The cup advertises, connectable, every 2 s. That is about 4 to 5 µA on average (estimated, not
measured) and lets a computer reach it within a couple of seconds.

## Pairing: proving the computer can see the cup

1. On the cup, hold both buttons for 5 seconds. It shows a 12-character code (60 random bits,
   Crockford base32: no I, L, O or U) for 5 minutes.
2. On the computer, run `/pen-pot:pair K7QM 2XRP 9DHT` in Claude Code.

The code never goes over the air. Both sides mix it with fresh random nonces into a key, and
each proves to the other that it holds the same key:

```
host -> cup  PAIR_START    02 10 host_nonce:16                  only accepted while a code is on screen
cup -> host  PAIR_NONCE    02 11 cup_nonce:16
             key = HMAC-SHA256(code, "pen-pot pair v2" | host_nonce | cup_nonce)
host -> cup  PAIR_CONFIRM  02 12 HMAC(key, "host" | host_nonce | cup_nonce)[:16]
cup -> host  PAIR_DONE     02 13 HMAC(key, "cup"  | host_nonce | cup_nonce)[:16]    or PAIR_FAIL 02 14
```

Three wrong codes end the pairing window. A device that only claims to be a Pen Pot can't
pair, because it can't see your cup's screen; an eavesdropper who records pairing would have to
guess 60 random bits. The key is stored on the computer readable only by you
(`cup.json`, mode 600), and in the cup's flash. Until a computer is paired, the hook never even
looks for a cup.

## Requests and verdicts

All integers are little-endian. `tag` is the first 8 bytes of HMAC-SHA256 with the pairing key.

```
REQUEST  host -> cup  02 01 id:u16 flags:u8 timeout_s:u8 nonce:8
                      len:u8 source | len:u8 title | len:u16 detail
                      tag("req" | everything before the tag)
CANCEL   host -> cup  02 02 id:u16 tag("can" | 02 02 id)
VERDICT  cup -> host  02 03 id:u16 verdict:u8 tag("ver" | SHA-256(the whole REQUEST frame) | 02 03 id verdict)
                      verdict: 1 = approve, 2 = deny
SET_MAP  host -> cup  02 20 map:9 tag("map" | 02 20 map)
```

The cup drops any REQUEST, CANCEL or SET_MAP whose tag is wrong. The computer ignores any
VERDICT whose tag is wrong, and because the tag covers a hash of the exact request (with its
random nonce), a verdict can't be replayed onto a different request.

Limits: source 24 bytes, title 40 (not empty), detail 400, timeout 1 to 255 s.

### You only approve what you've seen

The detail is shown in pages of up to 112 bytes (7 lines), never splitting a character. Silver
scrolls through the pages, then on to the next request. **Approve stays locked until every page
of that request has been on screen.** If the computer had to cut the detail to fit 400 bytes,
it sets flag `0x01` and the cup shows "Too long for the cup: answer on your computer": approve
is locked for good, deny still works.

### No answer is the default

The cup keeps a request until its `timeout_s` runs out. Then it removes the request from the
screen and **sends nothing**. The computer treats silence as "no answer" and carries on as if
the cup didn't exist: in Claude Code, the normal on-screen permission prompt appears. The cup
never sends a deny you didn't press for. If the computer stops waiting first, it sends CANCEL.

## Button map

Nine bytes: a version byte (`01`), then the action for each gesture, silver row first.

```
             tap   double-tap   hold   both-held
silver   [   1        2          6        5      ]     next, previous, register pen, display on/off
orange   [   0        4          3       (unused) ]    none, deny, approve
```

Actions: 0 none, 1 next, 2 previous, 3 approve, 4 deny, 5 display on/off, 6 register a new pen,
7 show the overview. "Both held" fires when you let go after 1 to 5 seconds.

Rules no map can break:
- **Approve only works on a hold** (or both held). The cup rejects a map that puts approve on a
  tap or double-tap, so a bump can never approve anything.
- **Both buttons for 5 seconds always means pairing.** It isn't in the map.
- Only the paired computer can change the map (SET_MAP is signed).
