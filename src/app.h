/* What the firmware does with each wake-up. Kept apart from main() so it can be tested on a computer.
 * SPDX-License-Identifier: MIT */
#ifndef PENPOT_APP_H
#define PENPOT_APP_H
#include "hal.h"

/* Load the button map and the paired computer's key, start Bluetooth advertising. */
void app_init(void);

/* Set the RTC alarm for whichever comes first: the next glow (or right now, if a glow should be
 * running), or the deadline of a waiting approval. */
void app_schedule_next_glow(void);

/* Handle one wake-up. If a button or a request interrupts a glow, that event is handled too, never dropped. */
void app_handle(wake_t event);

#endif
