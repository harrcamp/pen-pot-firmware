/* SPDX-License-Identifier: MIT */
#include "actions.h"
#include <string.h>

void action_map_defaults(action_map_t *m) {
    memset(m, ACT_NONE, sizeof *m);
    m->map[BTN_SILVER][GEST_TAP]        = ACT_NEXT;            /* scroll */
    m->map[BTN_SILVER][GEST_DOUBLE_TAP] = ACT_PREV;
    m->map[BTN_SILVER][GEST_HOLD]       = ACT_REGISTER_PEN;
    m->map[BTN_SILVER][GEST_BOTH_HOLD]  = ACT_DISPLAY_TOGGLE;  /* both buttons, held */
    m->map[BTN_ORANGE][GEST_HOLD]       = ACT_APPROVE;         /* yes: hold 1 s, never a tap */
    m->map[BTN_ORANGE][GEST_DOUBLE_TAP] = ACT_DENY;            /* no */
}

action_t action_for(const action_map_t *m, gesture_event_t e) {
    if (e.gesture == GEST_BOTH_LONG) return ACT_PAIR;                 /* fixed: pairing can't be remapped */
    if (e.gesture == GEST_BOTH_HOLD) return (action_t)m->map[BTN_SILVER][GEST_BOTH_HOLD];
    if (e.button >= BTN_COUNT || e.gesture >= GEST_COUNT) return ACT_NONE;
    return (action_t)m->map[e.button][e.gesture];
}

bool action_map_uses_double_tap(const action_map_t *m, button_id_t w) {
    return m->map[w][GEST_DOUBLE_TAP] != ACT_NONE;
}

size_t action_map_encode(const action_map_t *m, uint8_t out[ACTION_MAP_BYTES]) {
    out[0] = ACTION_MAP_VERSION;
    memcpy(out + 1, m->map, BTN_COUNT * GEST_COUNT);
    return ACTION_MAP_BYTES;
}

bool action_map_decode(action_map_t *m, const uint8_t *buf, size_t len) {
    if (len != ACTION_MAP_BYTES || buf[0] != ACTION_MAP_VERSION) return false;
    for (size_t i = 1; i < len; i++) if (buf[i] >= ACT_COUNT) return false;
    action_map_t t;
    memcpy(t.map, buf + 1, BTN_COUNT * GEST_COUNT);
    /* Safety rule that no remap can break: APPROVE only on a HOLD or BOTH_HOLD, so a bump or a tap never approves. */
    for (int w = 0; w < BTN_COUNT; w++)
        for (int g = 0; g < GEST_COUNT; g++)
            if (t.map[w][g] == ACT_APPROVE && g != GEST_HOLD && g != GEST_BOTH_HOLD) return false;
    *m = t;
    return true;
}
