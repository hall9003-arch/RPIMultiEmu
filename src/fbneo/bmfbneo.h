/*
 * bmfbneo.h - BMFBNeo bare-metal FinalBurn Neo (Arcade) definitions.
 *
 * BMFBNeo - A bare metal FinalBurn Neo arcade emulator for Raspberry Pi 4 & 5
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

#ifndef BMFBNEO_H_
#define BMFBNEO_H_

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define BMFBNEO_MAX_W 640
#define BMFBNEO_MAX_H 480

#define BMFBNEO_OSD_W 320
#define BMFBNEO_OSD_H 240

/* Vertical / TATE rotation modes */
#define BMFBNEO_TATE_OFF 0 /* Normal horizontal TV: auto-rotate vertical games upright */
#define BMFBNEO_TATE_CW  1 /* TATE monitor rotated 90 deg CW (unrotated raw vertical) */
#define BMFBNEO_TATE_CCW 2 /* TATE monitor rotated 90 deg CCW (180 deg flip) */

/* Neo Geo system mode */
#define BMFBNEO_NEO_MVS     0 /* MVS Arcade (Europe) */
#define BMFBNEO_NEO_AES     1 /* AES Home Console */
#define BMFBNEO_NEO_UNIBIOS 2 /* Universe BIOS */

struct bmfbneo_config {
	int tate_mode;
	int neogeo_mode;
	int diag_input; /* 0 = None, 1 = Hold Start */
	int swap_ports;
	int state_slot;
};

extern struct bmfbneo_config bmfb_cfg;

void bmfbneo_main(void);

int bmfbneo_load_rom(const char *path);
void bmfbneo_reset(void);
int bmfbneo_save_state(int slot);
int bmfbneo_load_state(int slot);
int bmfbneo_is_loaded(void);
const char *bmfbneo_get_rom_name(void);
void bmfbneo_get_status(char *buf, int len);
void bmfbneo_show_toast(const char *msg);
void bmfbneo_mark_options_dirty(void);
void bmfbneo_set_osd_mode(int active);
void bmfbneo_config_save(void);

#ifdef __cplusplus
}
#endif

#endif /* BMFBNEO_H_ */
