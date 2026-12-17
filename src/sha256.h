/* SHA-256 and HMAC-SHA256 (FIPS 180-4, RFC 2104). Small and dependency-free; a board with a
 * crypto block can swap in its own. SPDX-License-Identifier: MIT */
#ifndef PENPOT_SHA256_H
#define PENPOT_SHA256_H
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

typedef struct { uint32_t h[8]; uint64_t len; uint8_t buf[64]; size_t n; } sha256_t;
void sha256_init(sha256_t *s);
void sha256_update(sha256_t *s, const void *data, size_t len);
void sha256_final(sha256_t *s, uint8_t out[32]);
void sha256(const void *data, size_t len, uint8_t out[32]);

typedef struct { sha256_t inner, outer; } hmac_t;
void hmac_init(hmac_t *h, const uint8_t *key, size_t key_len);
void hmac_update(hmac_t *h, const void *data, size_t len);
void hmac_final(hmac_t *h, uint8_t out[32]);
/* Constant-time compare, so a wrong tag takes as long as a right one. */
bool ct_equal(const uint8_t *a, const uint8_t *b, size_t n);
#endif
