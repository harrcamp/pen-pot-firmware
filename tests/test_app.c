/* Host tests for the wake-up handling, with a fake board: a request from the computer that arrives during
 * a glow must be handled, and the glow must pick back up afterwards. */
#include <stdio.h>
#include <string.h>
#include "../src/app.h"
#include "../src/sun.h"
#include "../src/ui.h"

static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL: " __VA_ARGS__); printf("\n"); } } while (0)

/* ---- fake board ---- */
static const double LAT = 41.8781, LON = -87.6298;          /* Chicago */
static float clock_min;                                      /* minutes after 00:00 UTC, 2026-12-16 */
static wake_t script[16]; static int script_len, script_pos;
static float last_alarm; static int bar_lit, bar_frames, ble_reads, epd_clears, homes;

static uint32_t ms_now, both_from, both_until;                /* both buttons held during [from, until) */
wake_t hal_sleep_until_event(void) {
    wake_t ev = script_pos < script_len ? script[script_pos++] : WAKE_RTC_ALARM;
    if (ev == WAKE_RTC_ALARM) { clock_min += last_alarm; ms_now += (uint32_t)(last_alarm * 60000.0f); }
    if (ev == WAKE_BUTTON) { both_from = ms_now; both_until = ms_now + 1500; }   /* a 1.5 s two-button hold */
    return ev;
}
uint32_t hal_millis(void) { return ms_now; }
bool hal_button_down(int which) { (void)which; return ms_now >= both_from && ms_now < both_until; }
void hal_ble_advertise(uint32_t ms) { (void)ms; }
bool hal_ble_receive(uint8_t *b, size_t *l, int *c) { (void)b; (void)l; (void)c; ble_reads++; return false; }
void hal_ble_notify(const uint8_t *b, size_t l) { (void)b; (void)l; }
bool hal_ble_connected(void) { return false; }
bool hal_store_load(uint8_t k, uint8_t *b, size_t l) { (void)k; (void)b; (void)l; return false; }
void hal_store_save(uint8_t k, const uint8_t *b, size_t l) { (void)k; (void)b; (void)l; }
void hal_random(uint8_t *b, size_t l) { for (size_t i = 0; i < l; i++) b[i] = (uint8_t)(i * 37 + 11); }
void ui_show_approval(const approval_t *a, int i, int n, bool c) { (void)a; (void)i; (void)n; (void)c; }
void ui_show_verdict(verdict_t v) { (void)v; }
void ui_show_hint(const char *t) { (void)t; }
void ui_show_pairing_code(const char *c) { (void)c; }
void ui_show_paired(bool ok) { (void)ok; }
void ui_show_home(int waiting, bool paired) { (void)waiting; (void)paired; homes++; }
void hal_epd_show(const uint8_t *f, bool partial) { (void)f; (void)partial; }
void hal_epd_clear(void) { epd_clears++; }
void hal_light_bar(const rgb_t f[LIGHT_BAR_LEDS]) {
    bar_frames++; bar_lit = 0;
    for (int i = 0; i < LIGHT_BAR_LEDS; i++) bar_lit |= f[i].r | f[i].g | f[i].b;
}
bool hal_rtc_now(int *y, int *mo, int *d, float *m) { *y = 2026; *mo = 12; *d = 16; *m = clock_min; return true; }
void hal_rtc_alarm_in(float minutes) { last_alarm = minutes; }
bool hal_location(double *lat, double *lon) { *lat = LAT; *lon = LON; return true; }
void hal_delay_ms(uint32_t ms) { ms_now += ms; }

static void reset(float now, const wake_t *s, int n) {
    clock_min = now; if (n) memcpy(script, s, n * sizeof *s); script_len = n; script_pos = 0;
    last_alarm = 0; bar_lit = 0; bar_frames = 0; ble_reads = 0; epd_clears = 0; homes = 0;
}

int main(void) {
    sun_times_t sun = sun_times(2026, 12, 16, LAT, LON);

    /* 1. A request arrives over Bluetooth 20 s into the sunrise glow: it is read, and the bar is switched off first. */
    wake_t s1[] = { WAKE_RTC_ALARM, WAKE_BLE };
    reset(sun.sunrise_utc_min - 30, s1, 2);
    app_handle(WAKE_RTC_ALARM);
    CHECK(ble_reads == 1, "request that arrived during the glow was read (%d)", ble_reads);
    CHECK(!bar_lit, "light bar is off after the glow is interrupted");
    CHECK(script_pos == 2, "every scripted wake was consumed (%d)", script_pos);

    /* 2. Straight after, the next alarm is set to resume the glow within 10 s, not tomorrow. */
    app_schedule_next_glow();
    CHECK(last_alarm > 0 && last_alarm <= 10.0f / 60.0f + 1e-4f, "glow resumes soon (alarm in %.2f min)", last_alarm);

    /* 3. A glow with no interruptions runs to sunrise and turns the bar off, with nothing else handled. */
    reset(sun.sunrise_utc_min - 30, NULL, 0);
    app_handle(WAKE_RTC_ALARM);
    CHECK(ble_reads == 0 && !bar_lit && bar_frames > 100, "uninterrupted glow ran (%d frames) and ended dark", bar_frames);
    CHECK(clock_min >= sun.sunrise_utc_min, "glow lasted until sunrise");
    app_schedule_next_glow();
    CHECK(last_alarm > 60, "after sunrise, the next alarm is for the sunset glow (%.0f min)", last_alarm);

    app_init();
    /* 4. Both buttons held (display on/off) during a glow are handled too. */
    wake_t s4[] = { WAKE_BUTTON };
    reset(sun.sunset_utc_min - 10, s4, 1);
    app_handle(WAKE_RTC_ALARM);
    CHECK(epd_clears == 1, "both buttons during the glow turned the screen off (%d)", epd_clears);

    /* 5. Both held again turns the screen back on, to the home screen (nothing waiting). */
    reset(sun.sunset_utc_min + 60, NULL, 0);
    both_from = ms_now; both_until = ms_now + 1500;
    app_handle(WAKE_BUTTON);
    CHECK(homes >= 1, "screen back on shows the home screen (%d)", homes);

    printf(fails ? "app: %d FAILED\n" : "app: all tests passed\n", fails);
    return fails != 0;
}
