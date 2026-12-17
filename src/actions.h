/* What each gesture does. Fully programmable: the map is ten bytes, stored on the device and
 * rewritable over Bluetooth. Out of the box: silver scrolls, orange confirms.
 * SPDX-License-Identifier: MIT */
#ifndef PENPOT_ACTIONS_H
#define PENPOT_ACTIONS_H
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include "buttons.h"

typedef enum {
    ACT_NONE = 0,
    ACT_NEXT,            /* next pending approval, or next pen slot when nothing is waiting */
    ACT_PREV,
    ACT_APPROVE,         /* only acts on a pending approval */
    ACT_DENY,            /* only acts on a pending approval */
    ACT_DISPLAY_TOGGLE,
    ACT_REGISTER_PEN,    /* "this pen is new and full" */
    ACT_SHOW_OVERVIEW,
    ACT_COUNT,
    ACT_PAIR = 100       /* both buttons for 5 s; never in the map */
} action_t;

#define ACTION_MAP_VERSION 1
#define ACTION_MAP_BYTES   (1 + BTN_COUNT * GEST_COUNT)   /* version + map; BOTH_HOLD lives on the silver row */

typedef struct { uint8_t map[BTN_COUNT][GEST_COUNT]; } action_map_t;

void     action_map_defaults(action_map_t *m);
action_t action_for(const action_map_t *m, gesture_event_t e);
bool     action_map_uses_double_tap(const action_map_t *m, button_id_t which);
size_t   action_map_encode(const action_map_t *m, uint8_t out[ACTION_MAP_BYTES]);
bool     action_map_decode(action_map_t *m, const uint8_t *buf, size_t len);   /* false: rejected, m untouched */
#endif
