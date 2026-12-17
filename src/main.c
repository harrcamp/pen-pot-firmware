/* Pen Pot firmware: the main loop. Sleeps until something happens, does one job, sleeps again.
 * SPDX-License-Identifier: MIT */
#include "hal.h"
#include "sun.h"
#include "light_bar.h"
#include "pens.h"

static bool display_on = true;

static void schedule_next_glow(void) {
    int y, mo, d; float now; double lat, lon;
    if (!hal_rtc_now(&y, &mo, &d, &now) || !hal_location(&lat, &lon)) return;   /* glow needs clock + place */
    sun_times_t today = sun_times(y, mo, d, lat, lon), tomorrow = sun_times(y, mo, d + 1, lat, lon);
    /* sun_times normalises d + 1 through the Julian day, so month ends are fine */
    float wait = minutes_to_next_glow(&today, &tomorrow, now);
    if (wait > 0) hal_rtc_alarm_in(wait);
}

static void run_glow(void) {
    int y, mo, d; float now; double lat, lon;
    if (!hal_rtc_now(&y, &mo, &d, &now) || !hal_location(&lat, &lon)) return;
    sun_times_t sun = sun_times(y, mo, d, lat, lon);
    rgb_t frame[LIGHT_BAR_LEDS];
    float p;
    glow_kind_t kind;
    /* step every 10 s; a pen or a button interrupts and takes over, then the glow resumes on the next alarm */
    while ((kind = glow_phase(&sun, now, &p)) != GLOW_NONE) {
        glow_frame(kind, p, frame);
        hal_light_bar(frame);
        hal_rtc_alarm_in(10.0f / 60.0f);
        if (hal_sleep_until_event() != WAKE_RTC_ALARM) break;
        hal_rtc_now(&y, &mo, &d, &now);
    }
    rgb_t off[LIGHT_BAR_LEDS] = {0};
    hal_light_bar(off);
}

int main(void) {
    for (;;) {
        schedule_next_glow();
        switch (hal_sleep_until_event()) {
        case WAKE_BUMP:            pens_on_bump(display_on); break;        /* weigh, work out slot and pen, show it */
        case WAKE_BUTTON_CYCLE:
            if (hal_button_held(0, 2000)) pens_register_new(display_on);    /* hold: this pen is new and full */
            else pens_show_next_slot(display_on);
            break;
        case WAKE_BUTTON_DISPLAY:
            display_on = !display_on;
            if (display_on) pens_show_overview(); else hal_epd_clear();
            break;
        case WAKE_RTC_ALARM:       run_glow(); break;
        case WAKE_BLE:             /* app sets clock, location and pen models; see docs */ break;
        }
    }
}
