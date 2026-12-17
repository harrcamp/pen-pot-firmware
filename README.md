# Pen Pot firmware

Open-source firmware for the Pen Pot, a solar-powered pen holder that weighs each pen to show how much ink and writing it has left. MIT licensed: use it, change it, ship it.

## What it does

- **Sleeps almost all the time.** A motion sensor wakes it when a pen goes in or out. It weighs for about a second, updates the e-ink screen and goes back to sleep.
- **Screen.** After a pen moves: slot, ink left and writing left. Otherwise: a nine-slot overview.
- **Buttons.** Silver cycles through the slots (hold for 2 s to register a new, full pen). Orange turns the display on and off.
- **Light bar.** After a pen moves, it fills to that pen's ink level, red at the bottom to green at the top. For the 30 minutes before sunrise and before sunset, it glows: rose to gold before sunrise, gold to deep orange before sunset, climbing the bar and brightening slowly until the moment itself. The glow is deliberately dim, about 0.5 mWh a day, so it fits the solar budget.
- **Sunrise and sunset** are calculated on the device from the date and location with the NOAA solar equations (`src/sun.c`). No internet needed. The clock and location are set once from the phone app; until then, the glow stays off.

## Layout

| Path | What |
| --- | --- |
| `src/sun.c` | Sunrise and sunset from date, latitude and longitude |
| `src/light_bar.c` | Glow timing and colours, and the ink gauge |
| `src/main.c` | Sleep, wake, do one job, sleep |
| `src/app.c` | What each wake-up does; a pen or button during a glow is handled, then the glow resumes |
| `src/hal.h` | Everything board-specific; port the firmware by implementing this |
| `src/pens.h` | Pen tracking (next to write, against the bench prototype) |
| `tests/` | Host tests, run with `make test` |
| `tools/gen_expected.py` | Rebuilds the test reference data from the independent `astral` library |

## Tests

```
make test
```

Checks sunrise and sunset against `astral` for six cities on five dates (within 2 minutes), polar night, the glow window, the glow's daily energy, the ink gauge and the next-glow alarm. `tests/test_app.c` runs the wake-up handling against a fake board, including a pen dropped in mid-glow.

## Status

Early. The sunrise maths, light bar and main loop are written and tested on a computer. The hardware layer and pen tracking come next, once the board and microcontroller are chosen.

## Contributing

Pull requests welcome. Keep `make test` passing, and keep anything chip-specific behind `hal.h`.
