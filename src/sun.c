/* SPDX-License-Identifier: MIT */
#include "sun.h"
#include <math.h>

#define DEG (M_PI / 180.0)

static double julian_day(int y, int m, int d) {
    if (m <= 2) { y -= 1; m += 12; }
    int a = y / 100, b = 2 - a + a / 4;
    return floor(365.25 * (y + 4716)) + floor(30.6001 * (m + 1)) + d + b - 1524.5;
}

/* Equation of time (minutes) and solar declination (radians) at Julian century t. */
static void solar(double t, double *eqtime, double *decl) {
    double l0 = fmod(280.46646 + t * (36000.76983 + t * 0.0003032), 360.0);
    double m  = 357.52911 + t * (35999.05029 - 0.0001537 * t);
    double e  = 0.016708634 - t * (0.000042037 + 0.0000001267 * t);
    double c  = sin(m * DEG) * (1.914602 - t * (0.004817 + 0.000014 * t))
              + sin(2 * m * DEG) * (0.019993 - 0.000101 * t) + sin(3 * m * DEG) * 0.000289;
    double lam = l0 + c - 0.00569 - 0.00478 * sin((125.04 - 1934.136 * t) * DEG);
    double eps0 = 23.0 + (26.0 + (21.448 - t * (46.815 + t * (0.00059 - t * 0.001813))) / 60.0) / 60.0;
    double eps = eps0 + 0.00256 * cos((125.04 - 1934.136 * t) * DEG);
    *decl = asin(sin(eps * DEG) * sin(lam * DEG));
    double y = tan(eps * DEG / 2); y *= y;
    *eqtime = 4.0 / DEG * (y * sin(2 * l0 * DEG) - 2 * e * sin(m * DEG)
              + 4 * e * y * sin(m * DEG) * cos(2 * l0 * DEG)
              - 0.5 * y * y * sin(4 * l0 * DEG) - 1.25 * e * e * sin(2 * m * DEG));
}

/* One event, refined twice so the sun position is taken at the event itself. */
static bool event(double jd0, double lat, double lon, int rising, float *out) {
    const double zenith = 90.833 * DEG;           /* refraction + solar disc */
    double guess = 720.0;                          /* start from solar noon-ish */
    for (int i = 0; i < 3; i++) {
        double t = (jd0 + guess / 1440.0 - 2451545.0) / 36525.0, eqt, decl;
        solar(t, &eqt, &decl);
        double cosha = cos(zenith) / (cos(lat * DEG) * cos(decl)) - tan(lat * DEG) * tan(decl);
        if (cosha > 1.0 || cosha < -1.0) return false;
        double ha = acos(cosha) / DEG * (rising ? 1 : -1);
        guess = 720.0 - 4.0 * (lon + ha) - eqt;
    }
    *out = (float)guess;
    return true;
}

sun_times_t sun_times(int year, int month, int day, double lat, double lon) {
    sun_times_t r = {0};
    double jd0 = julian_day(year, month, day);
    r.has_sunrise = event(jd0, lat, lon, 1, &r.sunrise_utc_min);
    r.has_sunset  = event(jd0, lat, lon, 0, &r.sunset_utc_min);
    return r;
}
