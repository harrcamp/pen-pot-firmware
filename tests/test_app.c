/* Host tests for the wake-up handling, with a fake board: a pen dropped in during a glow must be weighed,
 * and the glow must pick back up afterwards. */
#include <stdio.h>
#include <string.h>
#include "../src/app.h"
#include "../src/sun.h"

static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL: " __VA_ARGS__); printf("\n"); } } while (0)

/* ---- fake board ---- */
static const double LAT = 41.8781, LON = -87.6298;          /* Chicago */
static float clock_min;                                      /* minutes after 00:00 UTC, 2026-12-16 */
static wake_t script[16]; static int script_len, script_pos;
static float last_alarm; static int bar_lit, bar_frames, bumps, epd_clears;

wake_t hal_sleep_until_event(void) {
    wake_t ev = script_pos < script_len ? script[script_pos++] : WAKE_RTC_ALARM;
    if (ev == WAKE_RTC_ALARM) clock_min += last_alarm;       /* time passes until the alarm */
    return ev;
}
bool hal_button_held(int which, uint32_t ms) { (void)which; (void)ms; return false; }
void hal_loadcells_read(int32_t out[4]) { memset(out, 0, 4 * sizeof out[0]); }
void hal_epd_show(const uint8_t *f, bool partial) { (void)f; (void)partial; }
void hal_epd_clear(void) { epd_clears++; }
void hal_light_bar(const rgb_t f[LIGHT_BAR_LEDS]) {
    bar_frames++; bar_lit = 0;
    for (int i = 0; i < LIGHT_BAR_LEDS; i++) bar_lit |= f[i].r | f[i].g | f[i].b;
}
bool hal_rtc_now(int *y, int *mo, int *d, float *m) { *y = 2026; *mo = 12; *d = 16; *m = clock_min; return true; }
void hal_rtc_alarm_in(float minutes) { last_alarm = minutes; }
bool hal_location(double *lat, double *lon) { *lat = LAT; *lon = LON; return true; }
void hal_delay_ms(uint32_t ms) { (void)ms; }

void pens_on_bump(bool display_on) { (void)display_on; bumps++; }
void pens_register_new(bool display_on) { (void)display_on; }
void pens_show_next_slot(bool display_on) { (void)display_on; }
void pens_show_overview(void) {}

static void reset(float now, const wake_t *s, int n) {
    clock_min = now; if (n) memcpy(script, s, n * sizeof *s); script_len = n; script_pos = 0;
    last_alarm = 0; bar_lit = 0; bar_frames = 0; bumps = 0; epd_clears = 0;
}

int main(void) {
    sun_times_t sun = sun_times(2026, 12, 16, LAT, LON);

    /* 1. A pen goes in 20 s into the sunrise glow: it is weighed, and the bar is switched off first. */
    wake_t s1[] = { WAKE_RTC_ALARM, WAKE_BUMP };
    reset(sun.sunrise_utc_min - 30, s1, 2);
    app_handle(WAKE_RTC_ALARM);
    CHECK(bumps == 1, "pen dropped in during the glow was weighed (%d)", bumps);
    CHECK(!bar_lit, "light bar is off after the glow is interrupted");
    CHECK(script_pos == 2, "every scripted wake was consumed (%d)", script_pos);

    /* 2. Straight after, the next alarm is set to resume the glow within 10 s, not tomorrow. */
    app_schedule_next_glow();
    CHECK(last_alarm > 0 && last_alarm <= 10.0f / 60.0f + 1e-4f, "glow resumes soon (alarm in %.2f min)", last_alarm);

    /* 3. A glow with no interruptions runs to sunrise and turns the bar off, with nothing weighed. */
    reset(sun.sunrise_utc_min - 30, NULL, 0);
    app_handle(WAKE_RTC_ALARM);
    CHECK(bumps == 0 && !bar_lit && bar_frames > 100, "uninterrupted glow ran (%d frames) and ended dark", bar_frames);
    CHECK(clock_min >= sun.sunrise_utc_min, "glow lasted until sunrise");
    app_schedule_next_glow();
    CHECK(last_alarm > 60, "after sunrise, the next alarm is for the sunset glow (%.0f min)", last_alarm);

    /* 4. The display button during a glow is handled too. */
    wake_t s4[] = { WAKE_BUTTON_DISPLAY };
    reset(sun.sunset_utc_min - 10, s4, 1);
    app_handle(WAKE_RTC_ALARM);
    CHECK(epd_clears == 1, "display button during the glow turned the screen off");

    printf(fails ? "app: %d FAILED\n" : "app: all tests passed\n", fails);
    return fails != 0;
}
