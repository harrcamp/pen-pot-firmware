/* What the firmware does with each wake-up. Kept apart from main() so it can be tested on a computer.
 * SPDX-License-Identifier: MIT */
#ifndef PENPOT_APP_H
#define PENPOT_APP_H
#include "hal.h"

/* Set the RTC alarm for the next glow (or for right now, if a glow should be running). */
void app_schedule_next_glow(void);

/* Handle one wake-up. If a pen or button interrupts a glow, that event is handled too, never dropped. */
void app_handle(wake_t event);

#endif
