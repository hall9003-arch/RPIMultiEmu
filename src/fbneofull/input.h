/*
 * input.h - BMFBNeoFull input mapping (gamepads, keyboard, GPIO, mouse).
 *
 * Part of the RPIMultiEmu project.
 *
 * This port layer is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#ifndef BMFBNEOFULL_INPUT_H_
#define BMFBNEOFULL_INPUT_H_

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum bmfbneofull_nav {
	BMFBF_NAV_NONE = 0,
	BMFBF_NAV_UP,
	BMFBF_NAV_DOWN,
	BMFBF_NAV_LEFT,
	BMFBF_NAV_RIGHT,
	BMFBF_NAV_ACCEPT,
	BMFBF_NAV_BACK,
	BMFBF_NAV_PGUP,
	BMFBF_NAV_PGDN
};

void bmfbneofull_input_init(void);
void bmfbneofull_input_poll_frame(int osd_open);

/* Libretro input query callbacks */
int16_t bmfbneofull_input_state(unsigned port, unsigned device, unsigned index,
                                unsigned id);

/* One-shot hotkey requests polled by main loop */
int bmfbneofull_input_take_osd_toggle(void);
int bmfbneofull_input_take_quick_save(void);
int bmfbneofull_input_take_quick_load(void);
int bmfbneofull_input_take_reset(void);

/* Inject a virtual coin press (from OSD) */
void bmfbneofull_input_inject_coin(int player);

/* OSD navigation poll */
enum bmfbneofull_nav bmfbneofull_input_poll_nav(void);

#ifdef __cplusplus
}
#endif

#endif /* BMFBNEOFULL_INPUT_H_ */
