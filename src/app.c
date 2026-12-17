/* SPDX-License-Identifier: MIT */
#include "app.h"
#include "sun.h"
#include "light_bar.h"
#include "pens.h"

#define GLOW_STEP_MIN (10.0f / 60.0f)   /* the glow is redrawn every 10 s */

static bool display_on = true;

void app_schedule_next_glow(void) {
    int y, mo, d; float now; double lat, lon;
    if (!hal_rtc_now(&y, &mo, &d, &now) || !hal_location(&lat, &lon)) return;   /* glow needs clock + place */
    sun_times_t today = sun_times(y, mo, d, lat, lon), tomorrow = sun_times(y, mo, d + 1, lat, lon);
    /* sun_times normalises d + 1 through the Julian day, so month ends are fine */
    float p;
    if (glow_phase(&today, now, &p) != GLOW_NONE) {   /* a pen or button cut a glow short: pick it back up */
        hal_rtc_alarm_in(GLOW_STEP_MIN);
        return;
    }
    float wait = minutes_to_next_glow(&today, &tomorrow, now);
    if (wait > 0) hal_rtc_alarm_in(wait);
}

/* Runs the glow until it ends or something else wakes the device.
 * Returns the event that interrupted it, or WAKE_RTC_ALARM if the glow simply finished. */
static wake_t run_glow(void) {
    int y, mo, d; float now; double lat, lon;
    if (!hal_rtc_now(&y, &mo, &d, &now) || !hal_location(&lat, &lon)) return WAKE_RTC_ALARM;
    sun_times_t sun = sun_times(y, mo, d, lat, lon);
    rgb_t frame[LIGHT_BAR_LEDS];
    float p;
    glow_kind_t kind;
    wake_t ev = WAKE_RTC_ALARM;
    while ((kind = glow_phase(&sun, now, &p)) != GLOW_NONE) {
        glow_frame(kind, p, frame);
        hal_light_bar(frame);
        hal_rtc_alarm_in(GLOW_STEP_MIN);
        ev = hal_sleep_until_event();
        if (ev != WAKE_RTC_ALARM) break;              /* hand the pen or button back to app_handle */
        hal_rtc_now(&y, &mo, &d, &now);
    }
    rgb_t off[LIGHT_BAR_LEDS] = {{0}};
    hal_light_bar(off);
    return ev;
}

void app_handle(wake_t ev) {
    for (;;) {
        switch (ev) {
        case WAKE_BUMP:            pens_on_bump(display_on); return;       /* weigh, work out slot and pen, show it */
        case WAKE_BUTTON_CYCLE:
            if (hal_button_held(0, 2000)) pens_register_new(display_on);    /* hold: this pen is new and full */
            else pens_show_next_slot(display_on);
            return;
        case WAKE_BUTTON_DISPLAY:
            display_on = !display_on;
            if (display_on) pens_show_overview(); else hal_epd_clear();
            return;
        case WAKE_RTC_ALARM:
            ev = run_glow();
            if (ev == WAKE_RTC_ALARM) return;                               /* glow finished, nothing pending */
            continue;                                                        /* a pen or button cut in: handle it */
        case WAKE_BLE:             /* app sets clock, location and pen models; see docs */ return;
        }
        return;
    }
}
