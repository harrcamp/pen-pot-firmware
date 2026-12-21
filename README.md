# Pen Pot firmware

Open-source firmware for the Pen Pot, a solar-powered pencil cup with two programmable buttons for your AI agents. When Claude Code needs your permission, the request shows on the cup: scroll with one button, approve or deny with the other. MIT licensed: use it, change it, ship it.

## What it does

- **Sleeps almost all the time.** A button press, a request from your computer or a sunrise or sunset glow wakes it. It does one job, updates the e-ink screen and goes back to sleep.
- **Screen.** The waiting request, page by page. Otherwise a quiet home screen: how many requests are waiting, and whether a computer is paired. E-ink keeps the picture with no power.
- **Buttons, fully programmable.** Out of the box, silver scrolls and orange confirms:
  - silver tap: next waiting request; double-tap: previous; hold: home screen
  - orange hold for 1 s: **approve** (the light bar fills while you hold); double-tap: **deny**
  - both held: display on or off; both held for 5 s: pair with a computer
  Remap any of it over Bluetooth (`docs/PROTOCOL.md`). One rule can't be remapped: approve only ever works on a hold, so a bump can't approve anything.
- **Approvals from your AI agents.** Claude Code (and anything else that speaks the protocol) can put a permission request on the cup: "Claude wants to run: git push origin main". Scroll with silver, hold orange to approve. If nobody answers in time, the cup says nothing and Claude Code asks on screen as usual. No answer is the default, never a deny.
  - **You only approve what you've seen.** A long command is split into pages, and approve stays locked until every page has been on screen. Anything too long to show in full can't be approved on the cup at all.
  - **Only your cup can answer.** Pairing uses a code typed from the cup's screen, and every message is signed. A device pretending to be a Pen Pot can't approve anything.
- **Light bar.** It pulses when a request arrives, fills while you hold to approve, and flashes the verdict. For the 30 minutes before sunrise and before sunset, it glows: rose to gold before sunrise, gold to deep orange before sunset, climbing the bar and brightening slowly until the moment itself. The glow is deliberately dim, about 0.5 mWh a day, so it fits the solar budget.
- **Sunrise and sunset** are calculated on the device from the date and location with the NOAA solar equations (`src/sun.c`). No internet needed. The clock and location are set once from the phone app; until then, the glow stays off.

## Layout

| Path | What |
| --- | --- |
| `src/sun.c` | Sunrise and sunset from date, latitude and longitude |
| `src/light_bar.c` | Glow timing and colours, and the approval feedback |
| `src/main.c` | Sleep, wake, do one job, sleep |
| `src/app.c` | What each wake-up does; a button or request during a glow is handled, then the glow resumes |
| `src/buttons.c` | Tap, double-tap, hold and both-held, from raw presses |
| `src/actions.c` | The programmable button map, and its safety rule |
| `src/approvals.c` | The approval queue, paging long commands, and the approve lock |
| `src/link.c`, `src/sha256.c` | Pairing and message signing (HMAC-SHA256) |
| `src/ui.h` | Screen layouts (approval screens: `docs/approval-screens.png`) |
| `bridge/claude-code/` | The Claude Code plugin that talks to the cup. No app |
| `tools/cup_sim.c` | A simulated cup (the real button and queue code) for testing the bridge |
| `docs/PROTOCOL.md` | The Bluetooth service, frames and button map |
| `src/hal.h` | Everything board-specific; port the firmware by implementing this |
| `tests/` | Host tests, run with `make test` |
| `tools/gen_expected.py` | Rebuilds the test reference data from the independent `astral` library |

## Tests

```
make test
```

Checks sunrise and sunset against `astral` for six cities on five dates (within 2 minutes), polar night, the glow window, the glow's daily energy and the next-glow alarm. `tests/test_app.c` runs the wake-up handling against a fake board, including a request arriving mid-glow, both buttons pressed mid-glow, and the home screen. Then the buttons, button map, approval queue, paging and pairing (94 checks), and the Claude Code bridge end to end against the simulated cup (26 checks): pairing with a right and a wrong code, approve, deny, a stray tap, letting go early, timing out, a long command that must be scrolled before it can be approved, one too long to approve at all, and a fake cup that tries to approve without the key.

## Approve Claude Code from your desk

In Claude Code:

```
/plugin install pen-pot --marketplace harrcamp/pen-pot-firmware
```

Then pair once: on the cup, hold both buttons for 5 seconds until a code appears, and type

```
/pen-pot:pair K7QM 2XRP 9DHT
```

(with your code). Your computer asks once to allow Bluetooth. That's the whole setup. There is no app and nothing running in the background:

- The plugin adds one hook. It runs only when Claude Code is about to ask you for permission.
- It looks for your cup for up to 4 seconds. Not nearby? It steps aside and you're asked on screen.
- If the cup is there, the request appears on it. Hold orange to approve, double-tap to deny, or ignore it and answer on screen.
- The first run installs a small Bluetooth library (`bleak`) into the plugin's own folder. Needs Python 3.9 or later, which macOS includes with the developer tools.

Change how long it waits with `PENPOT_TIMEOUT` (seconds, default 45).

## Status

Early. The sunrise maths, light bar, buttons, approvals and main loop are written and tested on a computer, and the Claude Code bridge, pairing and signing are tested against a simulated cup. Not yet tested: real Bluetooth hardware, and a live Claude Code session. The hardware layer and screens come next, once the board and microcontroller are chosen.

## Contributing

Pull requests welcome. Keep `make test` passing, and keep anything chip-specific behind `hal.h`.
