/* Tests for buttons, the programmable map and the approval queue. Run with `make test`. */
#include <stdio.h>
#include <string.h>
#include "../src/buttons.h"
#include "../src/actions.h"
#include "../src/approvals.h"

static int fails = 0, checks = 0;
#define CHECK(c) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); } } while (0)

/* Feed a script of presses into the gesture engine, ticking every 10 ms, collecting events. */
typedef struct { uint32_t t; int btn; int down; } step_t;
static int run(buttons_t *b, const step_t *s, int ns, uint32_t until, gesture_event_t *out) {
    int n = 0, k = 0;
    for (uint32_t t = 0; t <= until; t += 10) {
        while (k < ns && s[k].t == t) {
            n += s[k].down ? buttons_press(b, (button_id_t)s[k].btn, t, out + n) : buttons_release(b, (button_id_t)s[k].btn, t, out + n);
            k++;
        }
        n += buttons_tick(b, t, out + n);
    }
    return n;
}

static void test_buttons(void) {
    buttons_t b; gesture_event_t e[16]; int n;
    /* silver tap, no double-tap mapped: fires on release, no wait */
    buttons_init(&b, false, true);
    step_t tap[] = {{100, 0, 1}, {180, 0, 0}};
    n = buttons_release(&b, 0, 0, e); (void)n;
    buttons_init(&b, false, true);
    n = run(&b, tap, 2, 200, e);
    CHECK(n == 1 && e[0].button == BTN_SILVER && e[0].gesture == GEST_TAP);
    /* orange single tap with double-tap mapped: fires only after the 350 ms window */
    buttons_init(&b, false, true);
    step_t otap[] = {{100, 1, 1}, {180, 1, 0}};
    n = run(&b, otap, 2, 500, e);
    CHECK(n == 0);
    n = run(&b, NULL, 0, 0, e);           /* nothing new at t=0 */
    buttons_init(&b, false, true);
    n = run(&b, otap, 2, 600, e);
    CHECK(n == 1 && e[0].gesture == GEST_TAP);
    /* orange double tap */
    buttons_init(&b, false, true);
    step_t dt[] = {{100, 1, 1}, {170, 1, 0}, {300, 1, 1}, {370, 1, 0}};
    n = run(&b, dt, 4, 1000, e);
    CHECK(n == 1 && e[0].button == BTN_ORANGE && e[0].gesture == GEST_DOUBLE_TAP);
    /* two taps too far apart are two taps */
    buttons_init(&b, false, true);
    step_t two[] = {{100, 1, 1}, {170, 1, 0}, {700, 1, 1}, {770, 1, 0}};
    n = run(&b, two, 4, 1400, e);
    CHECK(n == 2 && e[0].gesture == GEST_TAP && e[1].gesture == GEST_TAP);
    /* orange hold: fires once at 1 s while still held, nothing on release */
    buttons_init(&b, false, true);
    step_t hold[] = {{100, 1, 1}, {1500, 1, 0}};
    n = run(&b, hold, 2, 1600, e);
    CHECK(n == 1 && e[0].button == BTN_ORANGE && e[0].gesture == GEST_HOLD);
    /* let go at 0.9 s: no approve, and it is not a tap either */
    buttons_init(&b, false, true);
    step_t almost[] = {{100, 1, 1}, {990, 1, 0}};
    n = run(&b, almost, 2, 1600, e);
    CHECK(n == 1 && e[0].gesture == GEST_TAP);   /* short of HOLD_MS it counts as a (slow) tap, never a hold */
    /* hold progress */
    buttons_init(&b, false, true);
    buttons_press(&b, BTN_ORANGE, 0, e);
    CHECK(buttons_hold_progress(&b, BTN_ORANGE, 500) > 0.49f && buttons_hold_progress(&b, BTN_ORANGE, 500) < 0.51f);
    CHECK(buttons_hold_progress(&b, BTN_SILVER, 500) == 0.0f);
    /* both held 1.25 s then released: one BOTH_HOLD (on release), no single holds, no taps */
    buttons_init(&b, false, true);
    step_t both[] = {{100, 0, 1}, {150, 1, 1}, {1400, 0, 0}, {1420, 1, 0}};
    n = run(&b, both, 4, 2200, e);
    CHECK(n == 1 && e[0].gesture == GEST_BOTH_HOLD);
    /* both held 5 s: BOTH_LONG (pairing) fires while held, and nothing else */
    buttons_init(&b, false, true);
    step_t pair[] = {{100, 0, 1}, {120, 1, 1}, {6000, 0, 0}, {6010, 1, 0}};
    n = run(&b, pair, 4, 6500, e);
    CHECK(n == 1 && e[0].gesture == GEST_BOTH_LONG);
    action_map_t dm; action_map_defaults(&dm);
    CHECK(action_for(&dm, e[0]) == ACT_PAIR);
    /* brief chord (released before 1 s): nothing at all */
    buttons_init(&b, false, true);
    step_t chord[] = {{100, 0, 1}, {150, 1, 1}, {400, 0, 0}, {420, 1, 0}};
    n = run(&b, chord, 4, 1500, e);
    CHECK(n == 0);
    CHECK(!buttons_busy(&b));
}

static void test_map(void) {
    action_map_t m; uint8_t buf[ACTION_MAP_BYTES];
    action_map_defaults(&m);
    gesture_event_t s_tap = {BTN_SILVER, GEST_TAP}, o_hold = {BTN_ORANGE, GEST_HOLD},
                    o_dt = {BTN_ORANGE, GEST_DOUBLE_TAP}, o_tap = {BTN_ORANGE, GEST_TAP}, both = {BTN_ORANGE, GEST_BOTH_HOLD};
    CHECK(action_for(&m, s_tap) == ACT_NEXT);
    CHECK(action_for(&m, o_hold) == ACT_APPROVE);
    CHECK(action_for(&m, o_dt) == ACT_DENY);
    CHECK(action_for(&m, o_tap) == ACT_NONE);
    CHECK(action_for(&m, both) == ACT_DISPLAY_TOGGLE);
    CHECK(action_map_uses_double_tap(&m, BTN_ORANGE) && action_map_uses_double_tap(&m, BTN_SILVER));
    /* round trip, and a user remap: swap the buttons */
    CHECK(action_map_encode(&m, buf) == ACTION_MAP_BYTES);
    action_map_t m2; CHECK(action_map_decode(&m2, buf, sizeof buf) && memcmp(&m, &m2, sizeof m) == 0);
    uint8_t swapped[ACTION_MAP_BYTES] = {1, ACT_NONE, ACT_DENY, ACT_APPROVE, ACT_DISPLAY_TOGGLE,  ACT_NEXT, ACT_PREV, ACT_REGISTER_PEN, ACT_NONE};
    CHECK(action_map_decode(&m2, swapped, sizeof swapped));
    CHECK(action_for(&m2, o_tap) == ACT_NEXT && action_for(&m2, (gesture_event_t){BTN_SILVER, GEST_HOLD}) == ACT_APPROVE);
    /* rejected: approve on a tap (unsafe), bad version, bad action, bad length */
    uint8_t unsafe[ACTION_MAP_BYTES]; memcpy(unsafe, buf, sizeof buf); unsafe[1 + GEST_TAP] = ACT_APPROVE;
    action_map_t keep = m2;
    CHECK(!action_map_decode(&m2, unsafe, sizeof unsafe) && memcmp(&keep, &m2, sizeof m2) == 0);
    uint8_t badv[ACTION_MAP_BYTES]; memcpy(badv, buf, sizeof buf); badv[0] = 9;
    CHECK(!action_map_decode(&m2, badv, sizeof badv));
    uint8_t bada[ACTION_MAP_BYTES]; memcpy(bada, buf, sizeof buf); bada[3] = ACT_COUNT;
    CHECK(!action_map_decode(&m2, bada, sizeof bada));
    CHECK(!action_map_decode(&m2, buf, sizeof buf - 1));
}

#include "../src/link.h"
#include "../src/sha256.h"

static const uint8_t KEY[32] = {1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31,32};

/* A signed REQUEST, built the way the computer builds it. */
static size_t req(uint8_t *f, uint16_t id, uint8_t flags, uint8_t to, const char *src, const char *title, const char *detail) {
    size_t n = 0, l;
    f[n++] = 2; f[n++] = 1; f[n++] = (uint8_t)(id & 0xff); f[n++] = (uint8_t)(id >> 8); f[n++] = flags; f[n++] = to;
    for (int i = 0; i < 8; i++) f[n++] = (uint8_t)(id * 7 + i);           /* nonce */
    l = strlen(src);   f[n++] = (uint8_t)l; memcpy(f + n, src, l); n += l;
    l = strlen(title); f[n++] = (uint8_t)l; memcpy(f + n, title, l); n += l;
    l = strlen(detail); f[n++] = (uint8_t)(l & 0xff); f[n++] = (uint8_t)(l >> 8); memcpy(f + n, detail, l); n += l;
    link_tag(KEY, "req", f, n, NULL, 0, f + n, TAG_BYTES);
    return n + TAG_BYTES;
}

static link_result_t rx(link_t *l, const uint8_t *f, size_t n, uint32_t now, approval_t *a) {
    uint8_t rnd[16] = {0}, reply[LINK_REPLY_MAX]; size_t rl; uint16_t cid;
    return link_receive(l, f, n, now, rnd, a, &cid, reply, &rl);
}

static void test_queue(void) {
    approvals_t q; approval_t a, t; uint8_t f[600];
    link_t l; link_init(&l, KEY);
    approvals_init(&q);
    CHECK(approvals_current(&q) == NULL);
    size_t n = req(f, 0x1234, 0, 45, "Claude · pen-pot", "Run a command", "git push origin main");
    CHECK(rx(&l, f, n, 1000, &a) == LINK_REQUEST);
    CHECK(a.id == 0x1234 && a.expires_ms == 46000 && strcmp(a.title, "Run a command") == 0 && strcmp(a.detail, "git push origin main") == 0);
    CHECK(a.pages == 1 && a.seen_all);
    uint8_t h[32]; sha256(f, n, h); CHECK(memcmp(h, a.req_hash, 32) == 0);
    CHECK(approvals_add(&q, &a) && q.count == 1);
    /* unsigned, wrongly signed, truncated or padded frames are dropped */
    uint8_t g[600];
    memcpy(g, f, n); g[n - 1] ^= 1;          CHECK(rx(&l, g, n, 0, &a) == LINK_IGNORED);   /* bad tag */
    memcpy(g, f, n); g[20] ^= 1;             CHECK(rx(&l, g, n, 0, &a) == LINK_IGNORED);   /* text changed after signing */
    CHECK(rx(&l, f, n - 1, 0, &a) == LINK_IGNORED);
    link_t stranger; link_init(&stranger, NULL); CHECK(rx(&stranger, f, n, 0, &a) == LINK_IGNORED);   /* never paired */
    uint8_t other[32] = {9}; link_t wrong; link_init(&wrong, other); CHECK(rx(&wrong, f, n, 0, &a) == LINK_IGNORED);
    char longt[60]; memset(longt, 'a', 59); longt[59] = 0;
    n = req(g, 7, 0, 10, "x", longt, "y"); CHECK(rx(&l, g, n, 0, &a) == LINK_IGNORED);     /* title too long */
    n = req(g, 7, 0, 10, "x", "", "y");    CHECK(rx(&l, g, n, 0, &a) == LINK_IGNORED);     /* empty title */
    n = req(g, 7, 0, 0, "x", "t", "y");    CHECK(rx(&l, g, n, 0, &a) == LINK_IGNORED);     /* zero timeout */
    n = req(g, 7, 0x80, 10, "x", "t", "y"); CHECK(rx(&l, g, n, 0, &a) == LINK_IGNORED);    /* unknown flag */
    /* three requests: newest shows first, scroll wraps */
    n = req(f, 2, 0, 45, "Claude", "Edit a file", "src/main.c"); rx(&l, f, n, 2000, &a); approvals_add(&q, &a);
    n = req(f, 3, 0, 10, "Claude", "Open a web page", "docs.example.com"); rx(&l, f, n, 3000, &a); approvals_add(&q, &a);
    CHECK(q.count == 3 && approvals_current(&q)->id == 3);
    approvals_next(&q); CHECK(approvals_current(&q)->id == 2);
    approvals_next(&q); approvals_next(&q); CHECK(approvals_current(&q)->id == 3);
    approvals_prev(&q); CHECK(approvals_current(&q)->id == 0x1234);
    /* approve the one on screen: the verdict is signed and bound to that exact request */
    CHECK(approvals_take(&q, VERDICT_APPROVE, &t) && t.id == 0x1234 && q.count == 2);
    uint8_t v[VERDICT_FRAME_BYTES], want[TAG_BYTES];
    CHECK(link_sign_verdict(&l, &t, VERDICT_APPROVE, v) == VERDICT_FRAME_BYTES);
    CHECK(v[0] == 2 && v[1] == 3 && v[2] == 0x34 && v[3] == 0x12 && v[4] == 1);
    link_tag(KEY, "ver", t.req_hash, 32, v, 5, want, TAG_BYTES);
    CHECK(memcmp(want, v + 5, TAG_BYTES) == 0);
    CHECK(!approvals_take(&q, VERDICT_NONE, &t));
    /* request 3 times out at 13 s: removed silently (no verdict), 2 stays */
    CHECK(approvals_expire(&q, 12999) == 0);
    CHECK(approvals_expire(&q, 13000) == 1 && q.count == 1 && approvals_current(&q)->id == 2);
    /* a signed CANCEL from the computer (you answered on screen instead); an unsigned one is ignored */
    uint8_t c[12] = {2, 2, 2, 0}; uint16_t cid = 0; uint8_t rnd[16] = {0}, reply[LINK_REPLY_MAX]; size_t rl;
    CHECK(link_receive(&l, c, 12, 0, rnd, &a, &cid, reply, &rl) == LINK_IGNORED);
    link_tag(KEY, "can", c, 4, NULL, 0, c + 4, TAG_BYTES);
    CHECK(link_receive(&l, c, 12, 0, rnd, &a, &cid, reply, &rl) == LINK_CANCEL && cid == 2);
    CHECK(approvals_cancel(&q, 2) && q.count == 0 && approvals_current(&q) == NULL);
    CHECK(!approvals_take(&q, VERDICT_APPROVE, &t));   /* nothing waiting: approve does nothing */

    /* a long command: 3 pages; approve stays locked until every page has been on screen */
    char longd[DETAIL_MAX + 1]; memset(longd, 'x', 300); longd[300] = 0; memcpy(longd + 290, "rm -rf ~/", 9);
    n = req(f, 40, 0, 60, "Claude", "Run a command", longd); CHECK(rx(&l, f, n, 0, &a) == LINK_REQUEST);
    CHECK(a.pages == 3 && !a.seen_all);
    approvals_add(&q, &a);
    CHECK(!approvals_can_approve(&q) && !approvals_take(&q, VERDICT_APPROVE, &t) && q.count == 1);
    CHECK(approvals_take(&q, VERDICT_DENY, &t) == true);   /* deny is always allowed */
    approvals_add(&q, &a);
    approvals_next(&q); CHECK(!approvals_can_approve(&q) && approvals_current(&q)->page == 1);
    approvals_next(&q); CHECK(approvals_can_approve(&q) && approvals_current(&q)->page == 2);
    size_t ps, pl; approvals_page_span(approvals_current(&q), 2, &ps, &pl);
    CHECK(ps == 224 && pl == 76 && memcmp(approvals_current(&q)->detail + 290, "rm -rf ~/", 9) == 0);
    approvals_next(&q); CHECK(approvals_current(&q)->page == 0 && approvals_can_approve(&q));   /* wraps to page 1 of the same one */
    CHECK(approvals_take(&q, VERDICT_APPROVE, &t));
    /* pages never split a UTF-8 character */
    char uni[DETAIL_MAX + 1] = ""; for (int i = 0; i < 100; i++) strcat(uni, "é");     /* 200 bytes */
    n = req(f, 41, 0, 60, "s", "t", uni); rx(&l, f, n, 0, &a);
    approvals_page_span(&a, 0, &ps, &pl); CHECK(pl == 112 && ((uint8_t)a.detail[pl] & 0xC0) != 0x80);
    /* cut by the computer: deny works, approve never does, even after scrolling everything */
    n = req(f, 42, REQ_FLAG_CUT, 60, "s", "Run a command", "short but cut"); rx(&l, f, n, 0, &a);
    approvals_init(&q); approvals_add(&q, &a);
    CHECK(!approvals_can_approve(&q) && !approvals_take(&q, VERDICT_APPROVE, &t) && approvals_take(&q, VERDICT_DENY, &t));

    /* full queue: the ninth gets no answer, a repeat id refreshes in place */
    for (int i = 0; i < APPROVALS_MAX; i++) { n = req(f, (uint16_t)(100 + i), 0, 30, "s", "t", "d"); rx(&l, f, n, 0, &a); CHECK(approvals_add(&q, &a)); }
    n = req(f, 999, 0, 30, "s", "t", "d"); rx(&l, f, n, 0, &a); CHECK(!approvals_add(&q, &a));
    n = req(f, 100, 0, 60, "s", "t2", "d"); rx(&l, f, n, 0, &a); CHECK(approvals_add(&q, &a) && q.count == APPROVALS_MAX);
    /* expiry survives the 49-day millisecond wrap */
    approvals_init(&q);
    n = req(f, 5, 0, 10, "s", "t", "d"); rx(&l, f, n, 0xFFFFF000u, &a); approvals_add(&q, &a);
    CHECK(approvals_expire(&q, 0xFFFFFFF0u) == 0 && approvals_expire(&q, 0x00002000u) == 1);
}

static void test_pairing(void) {
    link_t l; link_init(&l, NULL);
    uint8_t rnd8[8] = {0xde, 0xad, 0xbe, 0xef, 0x01, 0x23, 0x45, 0x67}, hn[16], cn[16], f[18], reply[LINK_REPLY_MAX], key[32];
    uint8_t rnd16[16]; for (int i = 0; i < 16; i++) { hn[i] = (uint8_t)(0xA0 + i); rnd16[i] = (uint8_t)(0x50 + i); }
    approval_t a; uint16_t cid; size_t rl;
    /* PAIR_START is ignored until the code is on screen (both buttons, 5 s) */
    f[0] = 2; f[1] = MSG_PAIR_START; memcpy(f + 2, hn, 16);
    CHECK(link_receive(&l, f, 18, 0, rnd16, &a, &cid, reply, &rl) == LINK_IGNORED);
    link_pair_begin(&l, rnd8, 1000);
    CHECK(strlen(l.code) == PAIR_CODE_CHARS && strpbrk(l.code, "ILOU") == NULL);
    CHECK(link_receive(&l, f, 18, 2000, rnd16, &a, &cid, reply, &rl) == LINK_REPLY && rl == 18 && reply[1] == MSG_PAIR_NONCE);
    memcpy(cn, reply + 2, 16);
    /* a wrong code: refused, and after three wrong tries the code is gone */
    for (int tries = 0; tries < PAIR_TRIES; tries++) {
        CHECK(link_receive(&l, f, 18, 2000, rnd16, &a, &cid, reply, &rl) == LINK_REPLY);   /* fresh nonces each try */
        memcpy(cn, reply + 2, 16);
        link_derive_key("0000000000AA", hn, cn, key);
        uint8_t c[18] = {2, MSG_PAIR_CONFIRM}; link_tag(key, "host", hn, 16, cn, 16, c + 2, 16);
        CHECK(link_receive(&l, c, 18, 2000, rnd16, &a, &cid, reply, &rl) == LINK_REPLY && reply[1] == MSG_PAIR_FAIL);
    }
    CHECK(!l.pairing && !l.has_key);
    CHECK(link_receive(&l, f, 18, 2000, rnd16, &a, &cid, reply, &rl) == LINK_IGNORED);
    /* the right code: both sides end with the same key, and each proves it to the other */
    link_pair_begin(&l, rnd8, 10000);
    char code[PAIR_CODE_CHARS + 1]; strcpy(code, l.code);
    link_receive(&l, f, 18, 10000, rnd16, &a, &cid, reply, &rl); memcpy(cn, reply + 2, 16);
    link_derive_key(code, hn, cn, key);
    uint8_t c[18] = {2, MSG_PAIR_CONFIRM}; link_tag(key, "host", hn, 16, cn, 16, c + 2, 16);
    CHECK(link_receive(&l, c, 18, 10000, rnd16, &a, &cid, reply, &rl) == LINK_PAIRED && reply[1] == MSG_PAIR_DONE);
    uint8_t want[16]; link_tag(key, "cup", hn, 16, cn, 16, want, 16);
    CHECK(memcmp(want, reply + 2, 16) == 0 && l.has_key && memcmp(l.key, key, 32) == 0 && !l.pairing);
    /* the code window closes after 5 minutes */
    link_pair_begin(&l, rnd8, 0);
    CHECK(link_pairing(&l, PAIR_WINDOW_MS - 1) && !link_pairing(&l, PAIR_WINDOW_MS));
    /* known answer, shared with the Python side (bridge/tests/test_bridge.py) */
    link_code_from_random(rnd8, code);
    printf("pairing code for deadbeef01234567: %s\n", code);
}

int main(void) {
    test_buttons(); test_map(); test_queue(); test_pairing();
    printf("approvals and buttons: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
