/* Pen Pot firmware: the main loop. Sleeps until something happens, does one job, sleeps again.
 * SPDX-License-Identifier: MIT */
#include "app.h"

int main(void) {
    app_init();
    for (;;) {
        app_schedule_next_glow();
        app_handle(hal_sleep_until_event());
    }
}
