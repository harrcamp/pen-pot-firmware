/* Two big buttons in, gestures out: tap, double-tap, hold, and both-held.
 * Pure logic with millisecond timestamps, so it runs the same on the device and in the tests.
 * SPDX-License-Identifier: MIT */
#ifndef PENPOT_BUTTONS_H
#define PENPOT_BUTTONS_H
#include <stdint.h>
#include <stdbool.h>

#define HOLD_MS        1000u   /* hold this long for a HOLD; the light bar fills while you do */
#define DOUBLE_TAP_MS   350u   /* second tap must start within this of the first release */
#define PAIR_HOLD_MS   5000u   /* both buttons this long: show a pairing code (not remappable) */

typedef enum { BTN_SILVER = 0, BTN_ORANGE = 1, BTN_COUNT = 2 } button_id_t;
/* BOTH_HOLD fires when both are released after 1 to 5 s. BOTH_LONG fires at 5 s and always means
 * "pair with a computer"; it sits outside the remappable range on purpose. */
typedef enum { GEST_TAP = 0, GEST_DOUBLE_TAP, GEST_HOLD, GEST_BOTH_HOLD, GEST_COUNT, GEST_BOTH_LONG = GEST_COUNT } gesture_t;
typedef struct { button_id_t button; gesture_t gesture; } gesture_event_t;

typedef struct {
    bool     down[BTN_COUNT], consumed[BTN_COUNT], tap_pending[BTN_COUNT], chord[BTN_COUNT];
    bool     both_armed;           /* both have been down together for 1 s: BOTH_HOLD on release */
    uint32_t both_at;
    uint32_t down_at[BTN_COUNT], tap_at[BTN_COUNT];
    bool     double_tap_enabled[BTN_COUNT];  /* off: taps fire on release with no 350 ms wait */
} buttons_t;

void  buttons_init(buttons_t *b, bool silver_double_tap, bool orange_double_tap);
/* Each returns how many events it wrote to out (at most 2). */
int   buttons_press(buttons_t *b, button_id_t which, uint32_t now_ms, gesture_event_t out[2]);
int   buttons_release(buttons_t *b, button_id_t which, uint32_t now_ms, gesture_event_t out[2]);
int   buttons_tick(buttons_t *b, uint32_t now_ms, gesture_event_t out[2]);
/* 0..1 while a lone button is held toward HOLD, else 0. Drives the light bar fill. */
float buttons_hold_progress(const buttons_t *b, button_id_t which, uint32_t now_ms);
/* True while anything is still in flight (held, or a tap waiting to see if it becomes a double). */
bool  buttons_busy(const buttons_t *b);
#endif
