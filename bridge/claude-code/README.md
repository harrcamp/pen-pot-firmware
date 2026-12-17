# Pen Pot for Claude Code

Approve Claude Code's permission requests from the buttons on your Pen Pot.

```
/plugin install pen-pot --marketplace harrcamp/pen-pot-firmware
```

Pair once: on the cup, hold both buttons for 5 seconds until a 12-character code appears, then run `/pen-pot:pair` followed by that code.

- **Silver:** tap to scroll. A long command has several pages; scroll through them all.
- **Orange:** hold for 1 second to approve (the light bar fills), or tap twice to deny. Approve only works once you've seen every page.
- **Do nothing:** after 45 seconds the request leaves the cup and Claude Code asks on screen as usual.

No app, no background process. One `PermissionRequest` hook runs only when Claude Code is about to ask you something. Until you pair, it does nothing at all. If the cup isn't within Bluetooth range, it steps aside within 4 seconds.

Security: the pairing code never travels over the air, and every message is signed (HMAC-SHA256) with the key it sets up, so only your cup can answer and only for the exact request it showed. Details in `docs/PROTOCOL.md`.

Questions and plans (`AskUserQuestion`, `ExitPlanMode`) are never sent to the cup; they stay on screen.

Settings (environment variables): `PENPOT_TIMEOUT` (seconds to wait, default 45, max 240), `PENPOT_FIND_S` (seconds to look for the cup, default 4). The pairing is kept in the plugin's data folder as `cup.json` (readable only by you); delete it to unpair.

MIT licensed.
