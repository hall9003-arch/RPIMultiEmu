/*
 * bmmame2003.h - BMMAME2003 bare-metal MAME 2003 (0.78 Arcade) definitions.
 *
 * BMMAME2003 - A bare metal MAME 2003 arcade emulator for Raspberry Pi 4 & 5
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
 * Note: The MAME 2003 (0.78) core itself is subject to its own non-commercial
 * license (see sdcard/licenses/MAME2003.txt).
 */

#ifndef BMMAME2003_H_
#define BMMAME2003_H_

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define BMMAME2003_MAX_W 640
#define BMMAME2003_MAX_H 480

#define BMMAME2003_OSD_W 320
#define BMMAME2003_OSD_H 240

/* Vertical / TATE rotation modes */
#define BMMAME2003_TATE_OFF 0 /* Normal horizontal TV: auto-rotate vertical games upright */
#define BMMAME2003_TATE_CW  1 /* TATE monitor rotated 90 deg CW (unrotated raw vertical) */
#define BMMAME2003_TATE_CCW 2 /* TATE monitor rotated 90 deg CCW (180 deg flip) */

/* Neo Geo BIOS selection (maps to mame2003_neogeo_bios) */
#define BMMAME2003_NEO_DEFAULT 0 /* default */
#define BMMAME2003_NEO_EURO    1 /* euro (MVS Europe) */
#define BMMAME2003_NEO_US      2 /* us (MVS USA) */
#define BMMAME2003_NEO_AES     3 /* asia-aes (Home Console) */
#define BMMAME2003_NEO_UNIBIOS 4 /* unibios33 (Universe BIOS 3.3) */
#define BMMAME2003_NEO_COUNT   5

struct bmmame2003_config {
	int tate_mode;
	int neogeo_bios;
	int skip_disclaimer; /* 1 = skip disclaimer & warnings on boot */
	int four_way;        /* 1 = 4-way joystick emulation on 8-way sticks */
	int mame_menu;       /* 1 = show MAME internal TAB menu */
	int swap_ports;
	int state_slot;
};

extern struct bmmame2003_config bmmame_cfg;

void bmmame2003_main(void);

int bmmame2003_load_rom(const char *path);
void bmmame2003_reset(void);
int bmmame2003_save_state(int slot);
int bmmame2003_load_state(int slot);
int bmmame2003_is_loaded(void);
const char *bmmame2003_get_rom_name(void);
void bmmame2003_get_status(char *buf, int len);
void bmmame2003_show_toast(const char *msg);
void bmmame2003_mark_options_dirty(void);
void bmmame2003_set_osd_mode(int active);
void bmmame2003_config_save(void);

#ifdef __cplusplus
}
#endif

#endif /* BMMAME2003_H_ */
