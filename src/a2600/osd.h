/*
 * osd.h - on-screen menu, ROM browser, and live Controller/Paddle Test for BM2600Pad.
 *
 * BM2600Pad - Bare-metal Atari 2600 emulator for Raspberry Pi 5 (RPIMultiEmu)
 *
 * This program is free software: you can redistribute it and/or modify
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

#ifndef BM2600_OSD_H_
#define BM2600_OSD_H_

#include "input.h"
#include <stdint.h>

/* OSD palette indices (installed in palette slots 240..249 while OSD is open) */
#define BM26_COL_BG     240
#define BM26_COL_PANEL  241
#define BM26_COL_BORDER 242
#define BM26_COL_TEXT   243
#define BM26_COL_MUTED  244
#define BM26_COL_HEADER 245
#define BM26_COL_SEL_BG 246
#define BM26_COL_ACCENT 247
#define BM26_COL_OK     248
#define BM26_COL_WARN   249

void bm2600_osd_init(void);
void bm2600_osd_open_menu(void);
void bm2600_osd_open_browser(void);
void bm2600_osd_close(void);
int  bm2600_osd_is_open(void);
int  bm2600_osd_is_test_mode(void);

void bm2600_osd_handle_nav(enum bm2600_nav nav);

void bm2600_osd_render(uint8_t *fb, int pitch, int vx, int vy, int vw, int vh);
void bm2600_osd_draw_toast(uint8_t *fb, int pitch, int vx, int vy, int vw, int vh,
                           const char *msg);

#endif /* BM2600_OSD_H_ */
