/*
 * osd.h - FBNeoFullPad RGB565 on-screen menu, SD/USB full-romset browser,
 * Controllers & Paddles configuration, and Live Controller & Paddle Test.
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

#ifndef FBNEOFULLPAD_OSD_H_
#define FBNEOFULLPAD_OSD_H_

#include "input.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void fbneofullpad_osd_init(void);
void fbneofullpad_osd_open(void);
void fbneofullpad_osd_close(void);
int  fbneofullpad_osd_is_open(void);
int  fbneofullpad_osd_is_test_mode(void);

/* Handles a single navigation event (also callable directly by unit tests). */
void fbneofullpad_osd_handle_nav(enum fbneofullpad_nav nav);

/* Renders the current OSD page into a 320x240 RGB565 buffer. */
void fbneofullpad_osd_render(uint16_t *fb, int pitch_pixels);

/* Polls nav input and renders one OSD frame into RGB565 buffer. */
void fbneofullpad_osd_frame(uint16_t *fb, int pitch_pixels);

/* Draws a bottom-centered RGB565 toast banner onto any game resolution. */
void fbneofullpad_osd_draw_toast(uint16_t *fb, int pitch_pixels, int view_w,
                                 int view_h, const char *text);

#ifdef __cplusplus
}
#endif

#endif /* FBNEOFULLPAD_OSD_H_ */
