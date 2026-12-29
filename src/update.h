/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A newer version from this app's GitHub releases: looked for soon after the start, offered in a box, put in over the old one (brickio's appupdate).
 * The same in Pneuma and Switchboard but for update_app.h. The looking and the fetching have a thread of their own, at the lowest urgency. */
#pragma once
#include <stdint.h>
/* once a frame. busy: don't show the box now. 1: the player wants the new version started: leave with status 75, and launch.sh starts it */
int upd_tick(uint32_t now, int busy);
int upd_box(void);              /* what the box shows now, 0: no box. It changes whenever the box has to be drawn again */
void upd_draw(uint32_t ink, uint32_t dim, uint32_t acc, uint32_t bg);
int upd_key(int button);        /* 1: the box took it */
void upd_finish(void);          /* before leaving: don't stop halfway through putting files in */
