/* SPDX-License-Identifier: MIT */
#include "approvals.h"
#include <string.h>

void approvals_init(approvals_t *q) { memset(q, 0, sizeof *q); }

static bool take_str(const uint8_t *buf, size_t len, size_t *pos, char *dst, size_t max, bool wide) {
    size_t hdr = wide ? 2 : 1;
    if (*pos + hdr > len) return false;
    size_t n = wide ? (size_t)(buf[*pos] | (buf[*pos + 1] << 8)) : buf[*pos];
    *pos += hdr;
    if (n > max || *pos + n > len) return false;
    for (size_t i = 0; i < n; i++) if (buf[*pos + i] == 0) return false;   /* no embedded NULs */
    memcpy(dst, buf + *pos, n); dst[n] = 0; *pos += n;
    return true;
}

void approvals_page_span(const approval_t *a, int page, size_t *start, size_t *len) {
    size_t total = strlen(a->detail), s = 0, e = 0;
    for (int p = 0; ; p++) {
        e = s + PAGE_BYTES < total ? s + PAGE_BYTES : total;
        while (e < total && e > s && ((uint8_t)a->detail[e] & 0xC0) == 0x80) e--;   /* don't split a character */
        if (p == page || e >= total) break;
        s = e;
    }
    *start = s; *len = e - s;
}

static uint8_t count_pages(const approval_t *a) {
    uint8_t n = 1; size_t s, l;
    for (;;) { approvals_page_span(a, n - 1, &s, &l); if (s + l >= strlen(a->detail)) return n; n++; }
}

/* body: id:u16 flags:u8 timeout_s:u8 nonce:8 | u8 source | u8 title | u16 detail */
bool approvals_parse_body(const uint8_t *b, size_t len, uint32_t now, approval_t *out) {
    memset(out, 0, sizeof *out);
    if (len < 12) return false;
    out->id = (uint16_t)(b[0] | (b[1] << 8));
    out->flags = b[2];
    uint8_t timeout_s = b[3];
    if (timeout_s == 0 || (out->flags & ~REQ_FLAG_CUT)) return false;
    size_t pos = 12;                                       /* skip the 8-byte nonce: it only makes each request unique */
    if (!take_str(b, len, &pos, out->source, SOURCE_MAX, false) ||
        !take_str(b, len, &pos, out->title, TITLE_MAX, false) ||
        !take_str(b, len, &pos, out->detail, DETAIL_MAX, true) || pos != len) return false;
    if (out->title[0] == 0) return false;
    out->expires_ms = now + (uint32_t)timeout_s * 1000u;
    out->pages = count_pages(out);
    out->seen = 1;
    out->seen_all = out->pages == 1;
    return true;
}

static void remove_at(approvals_t *q, int i) {
    memmove(&q->item[i], &q->item[i + 1], (size_t)(q->count - i - 1) * sizeof q->item[0]);
    q->count--;
    if (q->current > i || q->current >= q->count) q->current = q->current > 0 ? q->current - 1 : 0;
}

static int find(const approvals_t *q, uint16_t id) {
    for (int i = 0; i < q->count; i++) if (q->item[i].id == id) return i;
    return -1;
}

bool approvals_add(approvals_t *q, const approval_t *a) {
    int i = find(q, a->id);
    if (i >= 0) { q->item[i] = *a; return true; }
    if (q->count == APPROVALS_MAX) return false;
    memmove(&q->item[1], &q->item[0], (size_t)q->count * sizeof q->item[0]);
    q->item[0] = *a; q->count++; q->current = 0;
    return true;
}

bool approvals_cancel(approvals_t *q, uint16_t id) {
    int i = find(q, id);
    if (i < 0) return false;
    remove_at(q, i);
    return true;
}

int approvals_expire(approvals_t *q, uint32_t now) {
    int n = 0;
    for (int i = q->count - 1; i >= 0; i--)
        if ((int32_t)(now - q->item[i].expires_ms) >= 0) { remove_at(q, i); n++; }
    return n;
}

static void show_page(approval_t *a, int page) {
    a->page = (uint8_t)page;
    a->seen |= (uint8_t)(1u << page);
    a->seen_all = a->seen == (uint8_t)((1u << a->pages) - 1u);
}

void approvals_next(approvals_t *q) {
    if (!q->count) return;
    approval_t *a = &q->item[q->current];
    if (a->page + 1 < a->pages) { show_page(a, a->page + 1); return; }
    q->current = (q->current + 1) % q->count;
    show_page(&q->item[q->current], 0);
}

void approvals_prev(approvals_t *q) {
    if (!q->count) return;
    approval_t *a = &q->item[q->current];
    if (a->page > 0) { show_page(a, a->page - 1); return; }
    q->current = (q->current + q->count - 1) % q->count;
    approval_t *p = &q->item[q->current];
    show_page(p, p->pages - 1);
}

const approval_t *approvals_current(const approvals_t *q) {
    return q->count ? &q->item[q->current] : NULL;
}

bool approvals_can_approve(const approvals_t *q) {
    const approval_t *a = approvals_current(q);
    return a && a->seen_all && !(a->flags & REQ_FLAG_CUT);
}

bool approvals_take(approvals_t *q, verdict_t v, approval_t *taken) {
    if (!q->count || (v != VERDICT_APPROVE && v != VERDICT_DENY)) return false;
    if (v == VERDICT_APPROVE && !approvals_can_approve(q)) return false;
    *taken = q->item[q->current];
    remove_at(q, q->current);
    return true;
}
