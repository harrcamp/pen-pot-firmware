/* Host tests: sunrise/sunset within 2 minutes of an independent library, plus glow timing. */
#include <stdio.h>
#include <math.h>
#include "../src/sun.h"
#include "../src/light_bar.h"
#include "expected_sun.h"

static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL: " __VA_ARGS__); printf("\n"); } } while (0)

static float wrap(float a, float b) { float d = fmodf(a - b + 720.0f * 3, 1440.0f) - 720.0f; return fabsf(d); }

int main(void) {
    int n = sizeof SUN_CASES / sizeof SUN_CASES[0];
    float worst = 0;
    for (int i = 0; i < n; i++) {
        const sun_case_t *c = &SUN_CASES[i];
        sun_times_t s = sun_times(c->y, c->m, c->d, c->lat, c->lon);
        CHECK(s.has_sunrise && s.has_sunset, "%s %d-%d-%d no event", c->name, c->y, c->m, c->d);
        float er = wrap(s.sunrise_utc_min, c->rise), es = wrap(s.sunset_utc_min, c->set);
        if (er > worst) worst = er;
        if (es > worst) worst = es;
        CHECK(er < 2.0f, "%s %d-%02d-%02d sunrise off by %.1f min", c->name, c->y, c->m, c->d, er);
        CHECK(es < 2.0f, "%s %d-%02d-%02d sunset off by %.1f min", c->name, c->y, c->m, c->d, es);
    }
    printf("sun: %d cases, worst error %.2f min\n", n, worst);

    /* polar night: Tromso in late December has no sunrise */
    sun_times_t polar = sun_times(2026, 12, 21, 69.6492, 18.9553);
    CHECK(!polar.has_sunrise && !polar.has_sunset, "Tromso midwinter should have no sun events");

    /* glow window: Chicago 2026-12-16 */
    sun_times_t chi = sun_times(2026, 12, 16, 41.8781, -87.6298);
    float p; glow_kind_t k;
    k = glow_phase(&chi, chi.sunrise_utc_min - 31, &p);  CHECK(k == GLOW_NONE, "glow before window");
    k = glow_phase(&chi, chi.sunrise_utc_min - 30, &p);  CHECK(k == GLOW_SUNRISE && p < 0.01f, "sunrise glow starts at -30");
    k = glow_phase(&chi, chi.sunrise_utc_min - 15, &p);  CHECK(k == GLOW_SUNRISE && fabsf(p - 0.5f) < 0.01f, "half way");
    k = glow_phase(&chi, chi.sunrise_utc_min, &p);       CHECK(k == GLOW_NONE, "glow ends at sunrise");
    k = glow_phase(&chi, chi.sunset_utc_min - 10, &p);   CHECK(k == GLOW_SUNSET, "sunset glow");
    rgb_t f[LIGHT_BAR_LEDS];
    glow_frame(GLOW_SUNSET, 1.0f, f);
    int maxc = 0; for (int i = 0; i < LIGHT_BAR_LEDS; i++) { if (f[i].r > maxc) maxc = f[i].r; }
    CHECK(maxc <= GLOW_MAX_LEVEL, "glow stays dim (%d)", maxc);
    /* energy of two 30-minute glows a day, from the frames the firmware would actually show */
    double mwh = 0;
    for (int kind = GLOW_SUNRISE; kind <= GLOW_SUNSET; kind++)
        for (int sec = 0; sec < GLOW_LEAD_MIN * 60; sec += 5) {
            glow_frame((glow_kind_t)kind, sec / (GLOW_LEAD_MIN * 60.0f), f);
            double ma = 0;
            for (int i = 0; i < LIGHT_BAR_LEDS; i++) ma += (f[i].r + f[i].g + f[i].b) / 255.0 * LED_FULL_SCALE_MA;
            mwh += ma * LED_RAIL_V * 5.0 / 3600.0;
        }
    printf("glow energy: %.2f mWh per day\n", mwh);
    CHECK(mwh <= 0.6, "glow energy %.2f mWh/day over the 0.6 mWh budget", mwh);
    gauge_frame(38, 255, f);
    CHECK(f[0].r > 0 && f[3].r + f[3].g > 0 && f[4].r + f[4].g + f[4].b == 0, "gauge lights the bottom 38%%");
    float wait = minutes_to_next_glow(&chi, &chi, chi.sunrise_utc_min);
    CHECK(fabsf(wait - (chi.sunset_utc_min - 30 - chi.sunrise_utc_min)) < 0.01f, "next glow is sunset");

    printf("Chicago 2026-12-16: sunrise %02d:%02d, sunset %02d:%02d (CST, UTC-6)\n",
           (int)((chi.sunrise_utc_min - 360) / 60), (int)fmodf(chi.sunrise_utc_min - 360, 60),
           (int)((chi.sunset_utc_min - 360) / 60), (int)fmodf(chi.sunset_utc_min - 360, 60));
    printf(fails ? "%d FAILED\n" : "all tests passed\n", fails);
    return fails != 0;
}
