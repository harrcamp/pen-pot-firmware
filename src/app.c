/* SPDX-License-Identifier: MIT */
#include "app.h"
#include "sun.h"
#include "light_bar.h"
#include "pens.h"
#include "buttons.h"
#include "actions.h"
#include "approvals.h"
#include "link.h"
#include "ui.h"

#define GLOW_STEP_MIN (10.0f / 60.0f)   /* the glow is redrawn every 10 s */

static bool display_on = true;
static action_map_t amap;
static approvals_t queue;
static link_t lnk;

void app_init(void) {
    uint8_t buf[ACTION_MAP_BYTES], key[32];
    action_map_defaults(&amap);
    if (hal_store_load(STORE_BUTTON_MAP, buf, sizeof buf)) action_map_decode(&amap, buf, sizeof buf);
    link_init(&lnk, hal_store_load(STORE_HOST_KEY, key, sizeof key) ? key : NULL);
    approvals_init(&queue);
    hal_ble_advertise(2000);
}

/* ---------------- glow (from PR 1: an interrupted glow picks back up) ---------------- */

static float minutes_to_glow(void) {
    int y, mo, d; float now; double lat, lon;
    if (!hal_rtc_now(&y, &mo, &d, &now) || !hal_location(&lat, &lon)) return -1;   /* glow needs clock + place */
    sun_times_t today = sun_times(y, mo, d, lat, lon), tomorrow = sun_times(y, mo, d + 1, lat, lon);
    /* sun_times normalises d + 1 through the Julian day, so month ends are fine */
    float p;
    if (glow_phase(&today, now, &p) != GLOW_NONE) return GLOW_STEP_MIN;   /* a pen or button cut a glow short */
    return minutes_to_next_glow(&today, &tomorrow, now);
}

void app_schedule_next_glow(void) {
    float wait = minutes_to_glow();
    for (int i = 0; i < queue.count; i++) {                 /* an unanswered approval leaves on time */
        float m = (float)(int32_t)(queue.item[i].expires_ms - hal_millis()) / 60000.0f;
        if (m < 0.001f) m = 0.001f;
        if (wait <= 0 || m < wait) wait = m;
    }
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

/* ---------------- approvals and buttons ---------------- */

static void bar_off(void) { rgb_t off[LIGHT_BAR_LEDS] = {{0}}; hal_light_bar(off); }

static void show_queue(void) {
    const approval_t *a = approvals_current(&queue);
    if (link_pairing(&lnk, hal_millis())) ui_show_pairing_code(lnk.code);
    else if (a) ui_show_approval(a, queue.current, queue.count, approvals_can_approve(&queue));
    else if (display_on) pens_show_overview();
    else hal_epd_clear();
}

static void answer(verdict_t v) {
    approval_t a;
    if (!approvals_take(&queue, v, &a)) {             /* approve refused: not all of it was seen, or it was cut */
        const approval_t *c = approvals_current(&queue);
        if (c) {
            rgb_t f[LIGHT_BAR_LEDS];
            verdict_frame(0, f); hal_light_bar(f);
            ui_show_hint((c->flags & REQ_FLAG_CUT) ? "Too long for the cup: answer on your computer" : "Scroll to the end first");
            hal_delay_ms(900);
            bar_off();
            show_queue();
        }
        return;
    }
    uint8_t frame[VERDICT_FRAME_BYTES];
    hal_ble_notify(frame, link_sign_verdict(&lnk, &a, v, frame));
    rgb_t f[LIGHT_BAR_LEDS];
    verdict_frame(v == VERDICT_APPROVE, f);
    hal_light_bar(f);
    ui_show_verdict(v);
    hal_delay_ms(600);
    bar_off();
    show_queue();
}

static void do_action(action_t act) {
    bool pending = approvals_current(&queue) != NULL;
    switch (act) {
    case ACT_NEXT:  if (pending) { approvals_next(&queue); show_queue(); } else pens_show_next_slot(display_on); break;
    case ACT_PREV:  if (pending) { approvals_prev(&queue); show_queue(); } else pens_show_next_slot(display_on); break;
    case ACT_APPROVE: if (pending) answer(VERDICT_APPROVE); break;   /* nothing waiting: do nothing */
    case ACT_DENY:    if (pending) answer(VERDICT_DENY); break;
    case ACT_DISPLAY_TOGGLE: display_on = !display_on; show_queue(); break;
    case ACT_REGISTER_PEN: pens_register_new(display_on); break;
    case ACT_SHOW_OVERVIEW: pens_show_overview(); break;
    case ACT_PAIR: {
        uint8_t rnd[8];
        hal_random(rnd, sizeof rnd);
        link_pair_begin(&lnk, rnd, hal_millis());
        ui_show_pairing_code(lnk.code);
        break;
    }
    default: break;
    }
}

/* Runs from the first press until both buttons are up and no tap is waiting to become a double. */
static void handle_buttons(void) {
    buttons_t b;
    buttons_init(&b, action_map_uses_double_tap(&amap, BTN_SILVER), action_map_uses_double_tap(&amap, BTN_ORANGE));
    bool was[BTN_COUNT] = {false, false};
    bool filling = false;
    do {
        uint32_t now = hal_millis();
        gesture_event_t ev[6];
        int n = 0;
        for (int w = 0; w < BTN_COUNT; w++) {
            bool d = hal_button_down(w);
            if (d && !was[w]) n += buttons_press(&b, (button_id_t)w, now, ev + n);
            if (!d && was[w]) n += buttons_release(&b, (button_id_t)w, now, ev + n);
            was[w] = d;
        }
        n += buttons_tick(&b, now, ev + n);
        /* Fill the bar while a button whose HOLD approves is held, and approving is allowed. */
        float p = 0;
        if (approvals_can_approve(&queue))
            for (int w = 0; w < BTN_COUNT; w++)
                if (amap.map[w][GEST_HOLD] == ACT_APPROVE) {
                    float q = buttons_hold_progress(&b, (button_id_t)w, now);
                    if (q > p) p = q;
                }
        if (p > 0) { rgb_t f[LIGHT_BAR_LEDS]; hold_frame(p, f); hal_light_bar(f); filling = true; }
        else if (filling) { bar_off(); filling = false; }
        for (int i = 0; i < n; i++) do_action(action_for(&amap, ev[i]));
        hal_delay_ms(15);
    } while (buttons_busy(&b));
    if (filling) bar_off();
}

static void handle_ble(void) {
    uint8_t buf[512], reply[LINK_REPLY_MAX], rnd[16];
    size_t len = sizeof buf, rlen;
    int chr;
    while (hal_ble_receive(buf, &len, &chr)) {
        if (chr == CHR_REQUEST) {
            approval_t a; uint16_t cancel_id = 0;
            hal_random(rnd, sizeof rnd);
            switch (link_receive(&lnk, buf, len, hal_millis(), rnd, &a, &cancel_id, reply, &rlen)) {
            case LINK_REQUEST:
                if (approvals_add(&queue, &a)) {
                    show_queue();
                    rgb_t f[LIGHT_BAR_LEDS];
                    for (int s = 0; s <= 20; s++) { request_frame(s / 20.0f, f); hal_light_bar(f); hal_delay_ms(60); }
                    bar_off();
                }
                break;
            case LINK_CANCEL: if (approvals_cancel(&queue, cancel_id)) show_queue(); break;
            case LINK_PAIRED:
                hal_store_save(STORE_HOST_KEY, lnk.key, sizeof lnk.key);
                hal_ble_notify(reply, rlen);
                ui_show_paired(true);
                break;
            case LINK_REPLY:  hal_ble_notify(reply, rlen); if (!lnk.pairing) show_queue(); break;
            default: break;
            }
        } else if (chr == CHR_BUTTON_MAP) {
            /* Only the paired computer may remap the buttons: 02 20 <map> tag */
            if (len == 2 + ACTION_MAP_BYTES + TAG_BYTES && buf[0] == LINK_VERSION && buf[1] == MSG_SET_MAP &&
                link_verify(&lnk, "map", buf, len) && action_map_decode(&amap, buf + 2, ACTION_MAP_BYTES))
                hal_store_save(STORE_BUTTON_MAP, buf + 2, ACTION_MAP_BYTES);
        }
        len = sizeof buf;
    }
}

void app_handle(wake_t ev) {
    for (;;) {
        switch (ev) {
        case WAKE_BUMP:   pens_on_bump(display_on); return;       /* weigh, work out slot and pen, show it */
        case WAKE_BUTTON: handle_buttons(); return;
        case WAKE_BLE:    handle_ble(); return;
        case WAKE_RTC_ALARM:
            if (approvals_expire(&queue, hal_millis())) show_queue();   /* no answer: nothing is sent */
            if (lnk.pairing && !link_pairing(&lnk, hal_millis())) show_queue();
            ev = run_glow();
            if (ev == WAKE_RTC_ALARM) return;                       /* glow finished, nothing pending */
            continue;                                                /* a pen or button cut in: handle it */
        }
        return;
    }
}
