/*
 * bmfbneofull.h - BMFBNeoFull bare-metal Full FinalBurn Neo definitions.
 *
 * BMFBNeoFull - A bare metal full-romset FinalBurn Neo emulator for Raspberry Pi 4 & 5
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
 *
 * Note: The FinalBurn Neo core itself is subject to its own non-commercial
 * license (see sdcard/licenses/FBNeo.txt).
 */

#ifndef BMFBNEOFULL_H_
#define BMFBNEOFULL_H_

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define BMFBNEOFULL_MAX_W 640
#define BMFBNEOFULL_MAX_H 480

#define BMFBNEOFULL_OSD_W 320
#define BMFBNEOFULL_OSD_H 240

/* Vertical / TATE rotation modes */
#define BMFBNEOFULL_TATE_OFF 0 /* Normal horizontal TV: auto-rotate vertical games upright */
#define BMFBNEOFULL_TATE_CW  1 /* TATE monitor rotated 90 deg CW (unrotated raw vertical) */
#define BMFBNEOFULL_TATE_CCW 2 /* TATE monitor rotated 90 deg CCW (180 deg flip) */

/* Neo Geo system mode */
#define BMFBNEOFULL_NEO_MVS     0 /* MVS Arcade (Europe) */
#define BMFBNEOFULL_NEO_AES     1 /* AES Home Console */
#define BMFBNEOFULL_NEO_UNIBIOS 2 /* Universe BIOS */

struct bmfbneofull_config {
	int tate_mode;
	int neogeo_mode;
	int diag_input; /* 0 = None, 1 = Hold Start */
	int swap_ports;
	int state_slot;
};

extern struct bmfbneofull_config bmfbf_cfg;

void bmfbneofull_main(void);

int bmfbneofull_load_rom(const char *path);
void bmfbneofull_reset(void);
int bmfbneofull_save_state(int slot);
int bmfbneofull_load_state(int slot);
int bmfbneofull_is_loaded(void);
const char *bmfbneofull_get_rom_name(void);
void bmfbneofull_get_status(char *buf, int len);
void bmfbneofull_show_toast(const char *msg);
void bmfbneofull_mark_options_dirty(void);
void bmfbneofull_set_osd_mode(int active);
void bmfbneofull_config_save(void);

#ifdef __cplusplus
}
#endif

#endif /* BMFBNEOFULL_H_ */
