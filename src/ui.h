/* Screens. Drawn into a 128 x 296, 4-grey frame and pushed with a partial refresh; e-ink keeps the
 * picture with no power, so a waiting approval stays visible while the cup sleeps.
 * To be written with the screen driver; layouts are in docs/approval-screens.png.
 * SPDX-License-Identifier: MIT */
#ifndef PENPOT_UI_H
#define PENPOT_UI_H
#include "approvals.h"
/* "1 of 3", source, title, the current page of the detail ("page 2 of 3"), and the button hints.
 * The approve hint only shows when approve is allowed; a cut request says "Too long: answer on your computer". */
void ui_show_approval(const approval_t *a, int index, int count, bool can_approve);
void ui_show_verdict(verdict_t v);                         /* brief "Approved" / "Denied" */
void ui_show_hint(const char *text);                       /* e.g. "Scroll to the end first" */
void ui_show_pairing_code(const char *code12);             /* "Type this on your computer: K7QM 2XRP 9DHT" */
void ui_show_paired(bool ok);
/* Home: "Nothing waiting" or "3 waiting", plus whether a computer is paired. */
void ui_show_home(int waiting, bool paired);
#endif
