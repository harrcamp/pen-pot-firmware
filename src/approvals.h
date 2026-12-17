/* Approvals: requests from an agent on your computer (for example Claude Code asking to run a
 * command), shown on the e-ink screen and answered with the buttons.
 *
 * - No answer is the default. If nobody answers before the request's timeout, it leaves the
 *   screen and the cup sends nothing; the computer then asks on its own screen as usual.
 * - You only approve what you have seen. A long command is split into pages; silver scrolls
 *   through them, and approve stays locked until every page has been on screen. If the
 *   computer had to cut the text to fit, approve is locked for good: answer on the computer.
 *
 * Frames arrive already authenticated by link.c; this file never sees an unsigned request.
 * SPDX-License-Identifier: MIT */
#ifndef PENPOT_APPROVALS_H
#define PENPOT_APPROVALS_H
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#define APPROVALS_MAX      8
#define SOURCE_MAX        24      /* bytes of UTF-8, not counting the terminator */
#define TITLE_MAX         40
#define DETAIL_MAX       400
#define PAGE_BYTES       112      /* detail bytes per screen page (7 lines of 16 monospace characters) */
#define REQ_FLAG_CUT    0x01      /* the computer cut the detail to fit: never approvable on the cup */

typedef enum { VERDICT_NONE = 0, VERDICT_APPROVE = 1, VERDICT_DENY = 2 } verdict_t;

typedef struct {
    uint16_t id;
    uint8_t  flags;
    uint32_t expires_ms;
    uint8_t  req_hash[32];        /* SHA-256 of the signed request: the verdict is bound to exactly this */
    char source[SOURCE_MAX + 1], title[TITLE_MAX + 1], detail[DETAIL_MAX + 1];
    uint8_t  pages, page;         /* page on screen, 0-based; at most 8 (400 bytes / 112 per page) */
    uint8_t  seen;                /* one bit per page that has been on screen */
    bool     seen_all;            /* every page has been on screen */
} approval_t;

typedef struct { approval_t item[APPROVALS_MAX]; int count, current; } approvals_t;

/* Parse a REQUEST body (everything between the 2-byte header and the tag; see docs/PROTOCOL.md). */
bool approvals_parse_body(const uint8_t *body, size_t len, uint32_t now_ms, approval_t *out);
/* Byte range of one page of the detail, cut on a character boundary. */
void approvals_page_span(const approval_t *a, int page, size_t *start, size_t *len);

void approvals_init(approvals_t *q);
bool approvals_add(approvals_t *q, const approval_t *a);   /* false when full: that one gets no answer */
bool approvals_cancel(approvals_t *q, uint16_t id);
int  approvals_expire(approvals_t *q, uint32_t now_ms);    /* silent: expired means "no answer" */
void approvals_next(approvals_t *q);                       /* next page, then the next request */
void approvals_prev(approvals_t *q);
const approval_t *approvals_current(const approvals_t *q); /* NULL when nothing is waiting */
bool approvals_can_approve(const approvals_t *q);          /* every page seen, and nothing was cut */
/* Remove the one on screen and report it, so link.c can sign the verdict. Approve is refused
 * (returns false, nothing removed) unless approvals_can_approve(). */
bool approvals_take(approvals_t *q, verdict_t v, approval_t *taken);
#endif
