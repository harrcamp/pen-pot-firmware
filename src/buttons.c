/* SPDX-License-Identifier: MIT */
#include "buttons.h"
#include <string.h>

void buttons_init(buttons_t *b, bool silver_dt, bool orange_dt) {
    memset(b, 0, sizeof *b);
    b->double_tap_enabled[BTN_SILVER] = silver_dt;
    b->double_tap_enabled[BTN_ORANGE] = orange_dt;
}

static int emit(gesture_event_t out[2], int n, button_id_t w, gesture_t g) {
    out[n].button = w; out[n].gesture = g; return n + 1;
}

int buttons_press(buttons_t *b, button_id_t w, uint32_t now, gesture_event_t out[2]) {
    int n = 0;
    if (b->tap_pending[w] && now - b->tap_at[w] > DOUBLE_TAP_MS) {   /* too late for a double: the first was a tap */
        b->tap_pending[w] = false;
        n = emit(out, n, w, GEST_TAP);
    }
    b->down[w] = true; b->down_at[w] = now; b->consumed[w] = false; b->chord[w] = false;
    button_id_t o = (button_id_t)(1 - w);
    if (b->down[o]) {                                        /* both down: a chord, not two singles */
        b->chord[w] = b->chord[o] = true;
        b->both_at = now; b->both_armed = false;
        b->tap_pending[0] = b->tap_pending[1] = false;
    }
    return n;
}

int buttons_release(buttons_t *b, button_id_t w, uint32_t now, gesture_event_t out[2]) {
    int n = 0;
    bool both_were_down = b->down[0] && b->down[1];
    b->down[w] = false;
    if (b->chord[w]) {                                          /* part of a chord */
        if (both_were_down && b->both_armed && !b->consumed[w]) { /* first release after 1-5 s: BOTH_HOLD */
            b->consumed[0] = b->consumed[1] = true;
            n = emit(out, n, BTN_SILVER, GEST_BOTH_HOLD);
        }
        if (!b->down[1 - w]) { b->chord[0] = b->chord[1] = false; b->consumed[0] = b->consumed[1] = false; b->both_armed = false; }
        return n;
    }
    if (b->consumed[w]) { b->consumed[w] = false; return 0; }   /* a hold already fired */
    if (now - b->down_at[w] >= HOLD_MS) return 0;              /* long press that tick() never saw: ignore */
    if (!b->double_tap_enabled[w]) return emit(out, n, w, GEST_TAP);
    if (b->tap_pending[w]) {                                   /* second press began inside the window */
        b->tap_pending[w] = false;
        return emit(out, n, w, GEST_DOUBLE_TAP);
    }
    b->tap_pending[w] = true; b->tap_at[w] = now;
    return 0;
}

int buttons_tick(buttons_t *b, uint32_t now, gesture_event_t out[2]) {
    int n = 0;
    if (b->down[0] && b->down[1]) {
        if (!b->consumed[0] && now - b->both_at >= PAIR_HOLD_MS) {
            b->consumed[0] = b->consumed[1] = true;
            return emit(out, n, BTN_SILVER, GEST_BOTH_LONG);
        }
        if (now - b->both_at >= HOLD_MS) b->both_armed = true;
        return 0;
    }
    for (int w = 0; w < BTN_COUNT; w++) {
        if (b->down[w] && !b->consumed[w] && !b->chord[w] && now - b->down_at[w] >= HOLD_MS) {
            b->consumed[w] = true; b->tap_pending[w] = false;
            n = emit(out, n, (button_id_t)w, GEST_HOLD);
        } else if (!b->down[w] && b->tap_pending[w] && now - b->tap_at[w] > DOUBLE_TAP_MS) {
            b->tap_pending[w] = false;
            n = emit(out, n, (button_id_t)w, GEST_TAP);
        }
    }
    return n;
}

float buttons_hold_progress(const buttons_t *b, button_id_t w, uint32_t now) {
    if (!b->down[w] || b->consumed[w] || b->chord[w]) return 0.0f;
    float p = (float)(now - b->down_at[w]) / (float)HOLD_MS;
    return p > 1.0f ? 1.0f : p;
}

bool buttons_busy(const buttons_t *b) {
    for (int w = 0; w < BTN_COUNT; w++) if (b->down[w] || b->tap_pending[w] || b->chord[w]) return true;
    return false;
}
