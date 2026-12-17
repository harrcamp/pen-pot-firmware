/* The trusted link to one computer: pairing, and signing every message both ways.
 *
 * Pairing proves the computer can see this cup's screen. Hold both buttons for 5 s and the cup
 * shows a 12-character code (60 random bits). You type it on the computer. The code itself never
 * goes over the air: both sides mix it with fresh random nonces into a 256-bit key with
 * HMAC-SHA256, then prove to each other that they hold the same key. A wrong code is refused,
 * and three wrong tries end the pairing window.
 *
 * After pairing, every REQUEST and CANCEL must carry the computer's tag, and every VERDICT carries
 * the cup's tag, bound to a hash of the exact request it answers. A device that merely claims to
 * be a Pen Pot cannot approve anything, and a stranger's computer cannot put requests on the screen.
 * Wire format: docs/PROTOCOL.md. SPDX-License-Identifier: MIT */
#ifndef PENPOT_LINK_H
#define PENPOT_LINK_H
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include "approvals.h"

#define LINK_VERSION        2
#define MSG_REQUEST         0x01
#define MSG_CANCEL          0x02
#define MSG_VERDICT         0x03
#define MSG_PAIR_START      0x10
#define MSG_PAIR_NONCE      0x11
#define MSG_PAIR_CONFIRM    0x12
#define MSG_PAIR_DONE       0x13
#define MSG_PAIR_FAIL       0x14
#define MSG_SET_MAP         0x20      /* signed button map: 02 20 <map> tag */
#define TAG_BYTES           8
#define PAIR_CODE_CHARS     12
#define PAIR_WINDOW_MS      300000u      /* the code stays valid for 5 minutes */
#define PAIR_TRIES          3
#define VERDICT_FRAME_BYTES (5 + TAG_BYTES)
#define LINK_REPLY_MAX      18

typedef struct {
    bool     has_key;
    uint8_t  key[32];
    bool     pairing;
    uint32_t pair_until;
    char     code[PAIR_CODE_CHARS + 1];
    uint8_t  host_nonce[16], cup_nonce[16];
    bool     have_nonces;
    int      tries;
} link_t;

typedef enum { LINK_IGNORED = 0, LINK_REQUEST, LINK_CANCEL, LINK_REPLY, LINK_PAIRED } link_result_t;

void link_init(link_t *l, const uint8_t *key_or_null);
/* Start pairing: 8 random bytes make the code (shown by the caller). */
void link_pair_begin(link_t *l, const uint8_t rnd[8], uint32_t now_ms);
bool link_pairing(link_t *l, uint32_t now_ms);   /* still showing a code? (ends the window when it runs out) */
/* One frame from the computer. rnd16 is fresh randomness for a pairing nonce.
 * REQUEST fills *req; CANCEL fills *cancel_id; REPLY/PAIRED fill reply (send it as a notification). */
link_result_t link_receive(link_t *l, const uint8_t *buf, size_t len, uint32_t now_ms, const uint8_t rnd16[16],
                           approval_t *req, uint16_t *cancel_id, uint8_t reply[LINK_REPLY_MAX], size_t *reply_len);
/* True if buf (ending in an 8-byte tag) was signed by the paired computer under this label. */
bool link_verify(const link_t *l, const char *label, const uint8_t *buf, size_t len);
size_t link_sign_verdict(const link_t *l, const approval_t *a, verdict_t v, uint8_t out[VERDICT_FRAME_BYTES]);
/* Shared with the computer side and the tests. */
void link_code_from_random(const uint8_t rnd[8], char code[PAIR_CODE_CHARS + 1]);
void link_derive_key(const char *code, const uint8_t hn[16], const uint8_t cn[16], uint8_t key[32]);
void link_tag(const uint8_t key[32], const char *label, const uint8_t *a, size_t alen, const uint8_t *b, size_t blen,
              uint8_t *out, size_t out_len);
#endif
