/* A Pen Pot on your desk, minus the hardware: the real button, map, approval and link code driven
 * from a script, talking the real wire format over stdin/stdout. The bridge tests use it in place
 * of Bluetooth.
 *   usage           : cup_sim <script> [keyfile]     keyfile holds the paired key (hex); written on pairing
 *   stdin from host : "rx <hex>"            a frame written to the REQUEST characteristic
 *   script          : "<ms> press|release silver|orange" lines, or "<ms> wait"; times from start
 *   stdout to host  : "tx <hex>"            a notification (verdicts and pairing replies)
 *                     "screen ..." / "code ..." what the e-ink would show (for the log)
 * PENPOT_SIM_SEED=1 makes the "random" numbers fixed, so tests know the pairing code.
 * PENPOT_SIM_PAIRING=1 starts with a pairing code on screen.
 * SPDX-License-Identifier: MIT */
#ifndef _DEFAULT_SOURCE
#define _DEFAULT_SOURCE
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <poll.h>
#include <time.h>
#include <unistd.h>
#include "../src/buttons.h"
#include "../src/actions.h"
#include "../src/approvals.h"
#include "../src/link.h"

static void rnd(uint8_t *b, size_t n) {
    static const uint8_t fixed[8] = {0xde, 0xad, 0xbe, 0xef, 0x01, 0x23, 0x45, 0x67};
    if (getenv("PENPOT_SIM_SEED")) { for (size_t i = 0; i < n; i++) b[i] = fixed[i % 8] ^ (uint8_t)(i / 8); return; }
    FILE *f = fopen("/dev/urandom", "rb");
    if (!f || fread(b, 1, n, f) != n) exit(3);
    fclose(f);
}
static void hexout(const char *tag, const uint8_t *b, size_t n) {
    printf("%s ", tag); for (size_t i = 0; i < n; i++) printf("%02x", b[i]); printf("\n");
}
static uint32_t ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (uint32_t)(t.tv_sec * 1000 + t.tv_nsec / 1000000); }

typedef struct { uint32_t t; int btn; int down; } ev_t;

int main(int argc, char **argv) {
    ev_t script[64]; int ns = 0;
    if (argc > 1) {
        FILE *f = fopen(argv[1], "r");
        char what[16], which[16]; unsigned t;
        while (f && ns < 64 && fscanf(f, "%u %15s", &t, what) == 2) {
            if (strcmp(what, "wait") == 0) continue;
            if (fscanf(f, "%15s", which) != 1) break;
            script[ns].t = t; script[ns].btn = strcmp(which, "orange") == 0; script[ns].down = strcmp(what, "press") == 0; ns++;
        }
        if (f) fclose(f);
    }
    const char *keyfile = argc > 2 ? argv[2] : NULL;
    uint8_t key[32]; bool have_key = false;
    if (keyfile) {
        FILE *f = fopen(keyfile, "r");
        if (f) { have_key = true; for (int i = 0; i < 32; i++) { unsigned v; if (fscanf(f, "%2x", &v) != 1) have_key = false; key[i] = (uint8_t)v; } fclose(f); }
    }
    setvbuf(stdout, NULL, _IOLBF, 0);
    action_map_t m; action_map_defaults(&m);
    buttons_t b; buttons_init(&b, action_map_uses_double_tap(&m, BTN_SILVER), action_map_uses_double_tap(&m, BTN_ORANGE));
    approvals_t q; approvals_init(&q);
    link_t l; link_init(&l, have_key ? key : NULL);
    uint32_t t0 = ms(); int k = 0;
    if (getenv("PENPOT_SIM_PAIRING")) {           /* as if both buttons had just been held for 5 s */
        uint8_t r8[8]; rnd(r8, 8); link_pair_begin(&l, r8, t0); printf("code %s\n", l.code);
    }
    char line[2048];
    for (;;) {
        struct pollfd p = {0, POLLIN, 0};
        if (poll(&p, 1, 10) > 0) {
            if (!fgets(line, sizeof line, stdin)) break;
            if (strncmp(line, "rx ", 3) == 0) {
                uint8_t buf[600], reply[LINK_REPLY_MAX], r16[16]; size_t n = 0, rl; uint16_t cid = 0;
                for (char *h = line + 3; h[0] && h[1] && h[0] != '\n' && n < sizeof buf; h += 2) { unsigned v; sscanf(h, "%2x", &v); buf[n++] = (uint8_t)v; }
                approval_t a;
                rnd(r16, 16);
                switch (link_receive(&l, buf, n, ms(), r16, &a, &cid, reply, &rl)) {
                case LINK_REQUEST:
                    if (approvals_add(&q, &a)) printf("screen %u %s | %s | %s (%d pages)\n", a.id, a.source, a.title, a.detail, a.pages);
                    break;
                case LINK_CANCEL: approvals_cancel(&q, cid); printf("cancelled %u\n", cid); break;
                case LINK_PAIRED:
                    if (keyfile) { FILE *f = fopen(keyfile, "w"); for (int i = 0; i < 32; i++) fprintf(f, "%02x", l.key[i]); fclose(f); }
                    printf("paired\n");
                    hexout("tx", reply, rl);
                    break;
                case LINK_REPLY: hexout("tx", reply, rl); break;
                default: printf("ignored\n"); break;
                }
            }
        }
        uint32_t now = ms();
        gesture_event_t e[8]; int n = 0;
        while (k < ns && now - t0 >= script[k].t && n < 4) {
            n += script[k].down ? buttons_press(&b, (button_id_t)script[k].btn, now, e + n) : buttons_release(&b, (button_id_t)script[k].btn, now, e + n);
            k++;
        }
        n += buttons_tick(&b, now, e + n);
        for (int i = 0; i < n; i++) {
            action_t act = action_for(&m, e[i]);
            approval_t t; uint8_t v[VERDICT_FRAME_BYTES];
            if (act == ACT_NEXT) approvals_next(&q);
            else if (act == ACT_PREV) approvals_prev(&q);
            else if (act == ACT_PAIR) { uint8_t r8[8]; rnd(r8, 8); link_pair_begin(&l, r8, now); printf("code %s\n", l.code); }
            else if (act == ACT_APPROVE || act == ACT_DENY) {
                verdict_t vd = act == ACT_APPROVE ? VERDICT_APPROVE : VERDICT_DENY;
                if (approvals_take(&q, vd, &t)) hexout("tx", v, link_sign_verdict(&l, &t, vd, v));
                else if (approvals_current(&q)) printf("refused: %s\n", approvals_current(&q)->flags & REQ_FLAG_CUT ? "cut" : "scroll first");
            }
        }
        if (approvals_expire(&q, now)) printf("expired\n");
    }
    return 0;
}
