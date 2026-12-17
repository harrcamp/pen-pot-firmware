/* Pen tracking: which slot changed, which pen it is, ink and writing left. To be written
 * against the bench prototype; the maths is described in the README.
 * SPDX-License-Identifier: MIT */
#ifndef PENPOT_PENS_H
#define PENPOT_PENS_H
#include <stdbool.h>
void pens_on_bump(bool display_on);
void pens_register_new(bool display_on);
void pens_show_next_slot(bool display_on);
void pens_show_overview(void);
#endif
