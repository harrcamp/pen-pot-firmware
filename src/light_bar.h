/* The matte light bar beside the screen: an ink gauge after a pen moves, and a
 * slow glow for the 30 minutes before sunrise and before sunset.
 * SPDX-License-Identifier: MIT */
#ifndef PENPOT_LIGHT_BAR_H
#define PENPOT_LIGHT_BAR_H
#include <stdint.h>
#include "sun.h"

#define LIGHT_BAR_LEDS      8
#define GLOW_LEAD_MIN       30      /* glow starts this many minutes before the event */
#define GLOW_MAX_LEVEL      6       /* of 255: dim on purpose, it is a nudge and it runs on solar */
#define LED_FULL_SCALE_MA   2.0f    /* per colour channel at level 255, set by the LED driver */
#define LED_RAIL_V          3.3f

typedef struct { uint8_t r, g, b; } rgb_t;
typedef enum { GLOW_NONE, GLOW_SUNRISE, GLOW_SUNSET } glow_kind_t;

/* Which glow (if any) is due at now_utc_min, and how far through it we are (0..1). */
glow_kind_t glow_phase(const sun_times_t *sun, float now_utc_min, float *progress);

/* Fill frame[] for a glow at the given progress: brightens slowly, warm palette rising up the bar. */
void glow_frame(glow_kind_t kind, float progress, rgb_t frame[LIGHT_BAR_LEDS]);

/* Fill frame[] as an ink gauge: lit from the bottom to ink_pct, red at the bottom to green at the top. */
void gauge_frame(uint8_t ink_pct, uint8_t level, rgb_t frame[LIGHT_BAR_LEDS]);

/* Minutes until the next glow starts, so the device can sleep with one RTC alarm. */
float minutes_to_next_glow(const sun_times_t *today, const sun_times_t *tomorrow, float now_utc_min);

/* Approvals. While the orange button is held, the bar fills from the bottom in warm white;
 * it turns green when the hold completes (approved). A deny flashes it soft red once. */
void hold_frame(float progress, rgb_t frame[LIGHT_BAR_LEDS]);
void verdict_frame(int approved, rgb_t frame[LIGHT_BAR_LEDS]);
/* A new request arrived: one soft amber breath, so a glance tells you something is waiting. */
void request_frame(float t01, rgb_t frame[LIGHT_BAR_LEDS]);
#define APPROVAL_LEVEL 40   /* brighter than the glow: it only runs for a second or two */

#endif
