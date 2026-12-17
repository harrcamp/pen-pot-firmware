/* Hardware abstraction: one small file per board implements these. Nothing above this line
 * knows which chip it runs on, so anyone can port the firmware.
 * SPDX-License-Identifier: MIT */
#ifndef PENPOT_HAL_H
#define PENPOT_HAL_H
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include "light_bar.h"

typedef enum { WAKE_BUMP, WAKE_BUTTON, WAKE_RTC_ALARM, WAKE_BLE } wake_t;

wake_t   hal_sleep_until_event(void);               /* deep sleep; accelerometer, buttons, RTC or BLE wake it */
uint32_t hal_millis(void);                          /* monotonic, wraps after ~49 days (code is wrap-safe) */
bool     hal_button_down(int which);                /* 0 = silver, 1 = orange; debounced */
void     hal_loadcells_read(int32_t out[4]);        /* powers the bridges, averages ~1 s, powers them off */
void     hal_epd_show(const uint8_t *frame_128x296_2bpp, bool partial);
void     hal_epd_clear(void);
void     hal_light_bar(const rgb_t frame[LIGHT_BAR_LEDS]);   /* all zero powers the rail down */
bool     hal_rtc_now(int *y, int *mo, int *d, float *utc_min); /* false until the clock has been set once */
void     hal_rtc_alarm_in(float minutes);
bool     hal_location(double *lat, double *lon);    /* false until set once from the computer */
void     hal_delay_ms(uint32_t ms);
void     hal_random(uint8_t *buf, size_t len);      /* hardware random number generator */

/* Bluetooth LE. One custom GATT service (docs/PROTOCOL.md); every characteristic needs an
 * encrypted link. Trust does not rest on Bluetooth pairing alone: link.c signs every message
 * with a key set up by typing a code from the cup's screen. */
void     hal_ble_advertise(uint32_t interval_ms);  /* 0 stops; default 2000 ms, connectable */
bool     hal_ble_receive(uint8_t *buf, size_t *len, int *characteristic); /* next write from the host */
void     hal_ble_notify(const uint8_t *buf, size_t len);   /* VERDICT characteristic */
bool     hal_ble_connected(void);

/* Small persistent store (flash page) for the button map and settings. */
bool     hal_store_load(uint8_t key, uint8_t *buf, size_t len);
void     hal_store_save(uint8_t key, const uint8_t *buf, size_t len);

enum { CHR_REQUEST = 1, CHR_BUTTON_MAP = 2, CHR_SETTINGS = 3 };
enum { STORE_BUTTON_MAP = 1, STORE_HOST_KEY = 2 };
#endif
