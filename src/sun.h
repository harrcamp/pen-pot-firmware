/* Sunrise and sunset from date and location, using the NOAA solar position equations.
 * No network, no tables: the Pen Pot works this out itself every day.
 * SPDX-License-Identifier: MIT */
#ifndef PENPOT_SUN_H
#define PENPOT_SUN_H
#include <stdbool.h>

typedef struct {
    bool  has_sunrise;      /* false in polar night / midnight sun */
    bool  has_sunset;
    float sunrise_utc_min;  /* minutes after 00:00 UTC on the given date, may be <0 or >=1440 */
    float sunset_utc_min;
} sun_times_t;

/* lat: degrees north (+) / south (-); lon: degrees east (+) / west (-). */
sun_times_t sun_times(int year, int month, int day, double lat, double lon);

#endif
