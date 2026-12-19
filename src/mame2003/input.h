/*
 * input.h - BMMAME2003 input mapping (6-button arcade gamepads, keyboard, GPIO, mouse).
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

#ifndef BMMAME2003_INPUT_H_
#define BMMAME2003_INPUT_H_

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum bmmame2003_nav {
	BMMAME_NAV_NONE = 0,
	BMMAME_NAV_UP,
	BMMAME_NAV_DOWN,
	BMMAME_NAV_LEFT,
	BMMAME_NAV_RIGHT,
	BMMAME_NAV_ACCEPT,
	BMMAME_NAV_BACK,
	BMMAME_NAV_PGUP,
	BMMAME_NAV_PGDN
};

void bmmame2003_input_init(void);
void bmmame2003_input_poll_frame(int osd_open);

/* Libretro input query callbacks */
int16_t bmmame2003_input_state(unsigned port, unsigned device, unsigned index,
                               unsigned id);

/* One-shot hotkey requests polled by main loop */
int bmmame2003_input_take_osd_toggle(void);
int bmmame2003_input_take_quick_save(void);
int bmmame2003_input_take_quick_load(void);
int bmmame2003_input_take_reset(void);

/* Inject a virtual coin press (from OSD) */
void bmmame2003_input_inject_coin(int player);

/* OSD navigation poll */
enum bmmame2003_nav bmmame2003_input_poll_nav(void);

#ifdef __cplusplus
}
#endif

#endif /* BMMAME2003_INPUT_H_ */
