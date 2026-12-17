/* SPDX-License-Identifier: MIT */
#include "link.h"
#include "sha256.h"
#include <string.h>

static const char ALPHABET[] = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";   /* Crockford base32: no I, L, O, U */

void link_code_from_random(const uint8_t r[8], char code[PAIR_CODE_CHARS + 1]) {
    uint64_t v = 0;
    for (int i = 0; i < 8; i++) v = (v << 8) | r[i];
    for (int i = 0; i < PAIR_CODE_CHARS; i++) { code[i] = ALPHABET[v & 31]; v >>= 5; }
    code[PAIR_CODE_CHARS] = 0;
}

void link_derive_key(const char *code, const uint8_t hn[16], const uint8_t cn[16], uint8_t key[32]) {
    hmac_t h;
    hmac_init(&h, (const uint8_t *)code, strlen(code));
    hmac_update(&h, "pen-pot pair v2", 15);
    hmac_update(&h, hn, 16);
    hmac_update(&h, cn, 16);
    hmac_final(&h, key);
}

void link_tag(const uint8_t key[32], const char *label, const uint8_t *a, size_t alen, const uint8_t *b, size_t blen,
              uint8_t *out, size_t out_len) {
    uint8_t full[32];
    hmac_t h;
    hmac_init(&h, key, 32);
    hmac_update(&h, label, strlen(label));
    if (alen) hmac_update(&h, a, alen);
    if (blen) hmac_update(&h, b, blen);
    hmac_final(&h, full);
    memcpy(out, full, out_len);
}

void link_init(link_t *l, const uint8_t *key) {
    memset(l, 0, sizeof *l);
    if (key) { memcpy(l->key, key, 32); l->has_key = true; }
}

void link_pair_begin(link_t *l, const uint8_t rnd[8], uint32_t now) {
    link_code_from_random(rnd, l->code);
    l->pairing = true; l->pair_until = now + PAIR_WINDOW_MS; l->have_nonces = false; l->tries = 0;
}

bool link_pairing(link_t *l, uint32_t now) {
    if (l->pairing && (int32_t)(now - l->pair_until) >= 0) { l->pairing = false; memset(l->code, 0, sizeof l->code); }
    return l->pairing;
}

bool link_verify(const link_t *l, const char *label, const uint8_t *buf, size_t len) {
    uint8_t want[TAG_BYTES];
    if (!l->has_key || len < 2 + TAG_BYTES) return false;
    link_tag(l->key, label, buf, len - TAG_BYTES, NULL, 0, want, TAG_BYTES);
    return ct_equal(want, buf + len - TAG_BYTES, TAG_BYTES);
}

link_result_t link_receive(link_t *l, const uint8_t *buf, size_t len, uint32_t now, const uint8_t rnd16[16],
                           approval_t *req, uint16_t *cancel_id, uint8_t reply[LINK_REPLY_MAX], size_t *reply_len) {
    *reply_len = 0;
    if (len < 2 || buf[0] != LINK_VERSION) return LINK_IGNORED;
    switch (buf[1]) {
    case MSG_REQUEST:
        if (!link_verify(l, "req", buf, len)) return LINK_IGNORED;              /* unsigned or wrong key: drop it */
        if (!approvals_parse_body(buf + 2, len - 2 - TAG_BYTES, now, req)) return LINK_IGNORED;
        sha256(buf, len, req->req_hash);
        return LINK_REQUEST;
    case MSG_CANCEL:
        if (len != 4 + TAG_BYTES || !link_verify(l, "can", buf, len)) return LINK_IGNORED;
        *cancel_id = (uint16_t)(buf[2] | (buf[3] << 8));
        return LINK_CANCEL;
    case MSG_PAIR_START:
        if (len != 18 || !link_pairing(l, now)) return LINK_IGNORED;      /* only while a code is on screen */
        memcpy(l->host_nonce, buf + 2, 16);
        memcpy(l->cup_nonce, rnd16, 16);
        l->have_nonces = true;
        reply[0] = LINK_VERSION; reply[1] = MSG_PAIR_NONCE; memcpy(reply + 2, l->cup_nonce, 16);
        *reply_len = 18;
        return LINK_REPLY;
    case MSG_PAIR_CONFIRM: {
        if (len != 18 || !link_pairing(l, now) || !l->have_nonces) return LINK_IGNORED;
        uint8_t key[32], want[16];
        link_derive_key(l->code, l->host_nonce, l->cup_nonce, key);
        link_tag(key, "host", l->host_nonce, 16, l->cup_nonce, 16, want, 16);
        reply[0] = LINK_VERSION;
        if (!ct_equal(want, buf + 2, 16)) {
            l->have_nonces = false;
            if (++l->tries >= PAIR_TRIES) { l->pairing = false; memset(l->code, 0, sizeof l->code); }
            reply[1] = MSG_PAIR_FAIL; *reply_len = 2;
            return LINK_REPLY;
        }
        memcpy(l->key, key, 32); l->has_key = true;
        l->pairing = false; memset(l->code, 0, sizeof l->code);
        reply[1] = MSG_PAIR_DONE;
        link_tag(key, "cup", l->host_nonce, 16, l->cup_nonce, 16, reply + 2, 16);
        *reply_len = 18;
        return LINK_PAIRED;
    }
    default:
        return LINK_IGNORED;
    }
}

size_t link_sign_verdict(const link_t *l, const approval_t *a, verdict_t v, uint8_t f[VERDICT_FRAME_BYTES]) {
    f[0] = LINK_VERSION; f[1] = MSG_VERDICT; f[2] = (uint8_t)(a->id & 0xff); f[3] = (uint8_t)(a->id >> 8); f[4] = (uint8_t)v;
    link_tag(l->key, "ver", a->req_hash, 32, f, 5, f + 5, TAG_BYTES);
    return VERDICT_FRAME_BYTES;
}
