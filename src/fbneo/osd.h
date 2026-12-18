/*
 * osd.h - BMFBNeo RGB565 on-screen menu and SD/USB arcade ROM browser.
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

#ifndef BMFBNEO_OSD_H_
#define BMFBNEO_OSD_H_

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void bmfbneo_osd_init(void);
void bmfbneo_osd_open(void);
void bmfbneo_osd_close(void);
int bmfbneo_osd_is_open(void);

/* Runs one OSD frame (polls nav input and draws into RGB565 buffer). */
void bmfbneo_osd_frame(uint16_t *fb, int pitch_pixels);

/* Draws a bottom-centered RGB565 toast banner onto any game resolution. */
void bmfbneo_osd_draw_toast(uint16_t *fb, int pitch_pixels, int view_w,
                            int view_h, const char *text);

#ifdef __cplusplus
}
#endif

#endif /* BMFBNEO_OSD_H_ */
