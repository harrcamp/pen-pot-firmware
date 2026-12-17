/* Hardware abstraction: one small file per board implements these. Nothing above this line
 * knows which chip it runs on, so anyone can port the firmware.
 * SPDX-License-Identifier: MIT */
#ifndef PENPOT_HAL_H
#define PENPOT_HAL_H
#include <stdint.h>
#include <stdbool.h>
#include "light_bar.h"

typedef enum { WAKE_BUMP, WAKE_BUTTON_CYCLE, WAKE_BUTTON_DISPLAY, WAKE_RTC_ALARM, WAKE_BLE } wake_t;

wake_t hal_sleep_until_event(void);                 /* deep sleep; accelerometer, buttons, RTC or BLE wake it */
bool   hal_button_held(int which, uint32_t ms);     /* 0 = silver cycle, 1 = orange display */
void   hal_loadcells_read(int32_t out[4]);          /* powers the bridges, averages ~1 s, powers them off */
void   hal_epd_show(const uint8_t *frame_128x296_2bpp, bool partial);
void   hal_epd_clear(void);
void   hal_light_bar(const rgb_t frame[LIGHT_BAR_LEDS]);   /* NULL-equivalent: all zero powers the rail down */
bool   hal_rtc_now(int *y, int *mo, int *d, float *utc_min); /* false until the clock has been set once */
void   hal_rtc_alarm_in(float minutes);
bool   hal_location(double *lat, double *lon);      /* false until set once from the app */
void   hal_delay_ms(uint32_t ms);
#endif
