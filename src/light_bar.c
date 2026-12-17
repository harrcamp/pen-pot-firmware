/* SPDX-License-Identifier: MIT */
#include "light_bar.h"

static rgb_t mix(rgb_t a, rgb_t b, float t) {
    rgb_t o = { (uint8_t)(a.r + (b.r - a.r) * t), (uint8_t)(a.g + (b.g - a.g) * t), (uint8_t)(a.b + (b.b - a.b) * t) };
    return o;
}
static rgb_t scale(rgb_t c, float k) {
    rgb_t o = { (uint8_t)(c.r * k), (uint8_t)(c.g * k), (uint8_t)(c.b * k) };
    return o;
}

glow_kind_t glow_phase(const sun_times_t *sun, float now, float *progress) {
    if (sun->has_sunrise && now >= sun->sunrise_utc_min - GLOW_LEAD_MIN && now < sun->sunrise_utc_min) {
        *progress = (now - (sun->sunrise_utc_min - GLOW_LEAD_MIN)) / GLOW_LEAD_MIN;
        return GLOW_SUNRISE;
    }
    if (sun->has_sunset && now >= sun->sunset_utc_min - GLOW_LEAD_MIN && now < sun->sunset_utc_min) {
        *progress = (now - (sun->sunset_utc_min - GLOW_LEAD_MIN)) / GLOW_LEAD_MIN;
        return GLOW_SUNSET;
    }
    *progress = 0;
    return GLOW_NONE;
}

void glow_frame(glow_kind_t kind, float p, rgb_t f[LIGHT_BAR_LEDS]) {
    /* sunrise: deep rose at the bottom to pale gold at the top, brightening towards the event;
       sunset: gold at the top to deep orange-red at the bottom, also brightening as it nears */
    const rgb_t sr_lo = {200, 70, 60}, sr_hi = {255, 200, 120};
    const rgb_t ss_lo = {230, 60, 20}, ss_hi = {255, 170, 60};
    float bright = (GLOW_MAX_LEVEL / 255.0f) * (0.15f + 0.85f * p * p);   /* slow start */
    float lit = 0.25f + 0.75f * p;                                          /* light climbs the bar */
    for (int i = 0; i < LIGHT_BAR_LEDS; i++) {
        float h = (float)i / (LIGHT_BAR_LEDS - 1);                          /* 0 = bottom */
        rgb_t c = kind == GLOW_SUNRISE ? mix(sr_lo, sr_hi, h) : mix(ss_lo, ss_hi, h);
        float on = h <= lit ? 1.0f : (h - lit < 0.15f ? 1.0f - (h - lit) / 0.15f : 0.0f);
        f[i] = kind == GLOW_NONE ? (rgb_t){0, 0, 0} : scale(c, bright * on);
    }
}

void gauge_frame(uint8_t ink, uint8_t level, rgb_t f[LIGHT_BAR_LEDS]) {
    const rgb_t red = {240, 60, 50}, amber = {250, 170, 40}, green = {80, 220, 140};
    float fill = ink / 100.0f * LIGHT_BAR_LEDS;
    for (int i = 0; i < LIGHT_BAR_LEDS; i++) {
        float h = (float)i / (LIGHT_BAR_LEDS - 1);
        rgb_t c = h < 0.5f ? mix(red, amber, h * 2) : mix(amber, green, (h - 0.5f) * 2);
        float on = fill >= i + 1 ? 1.0f : (fill > i ? fill - i : 0.0f);
        f[i] = scale(c, on * level / 255.0f);
    }
}

float minutes_to_next_glow(const sun_times_t *today, const sun_times_t *tomorrow, float now) {
    float starts[4]; int n = 0;
    if (today->has_sunrise) starts[n++] = today->sunrise_utc_min - GLOW_LEAD_MIN;
    if (today->has_sunset)  starts[n++] = today->sunset_utc_min - GLOW_LEAD_MIN;
    if (tomorrow->has_sunrise) starts[n++] = tomorrow->sunrise_utc_min - GLOW_LEAD_MIN + 1440;
    if (tomorrow->has_sunset)  starts[n++] = tomorrow->sunset_utc_min - GLOW_LEAD_MIN + 1440;
    float best = -1;
    for (int i = 0; i < n; i++)
        if (starts[i] > now && (best < 0 || starts[i] < best)) best = starts[i];
    return best < 0 ? -1 : best - now;
}
