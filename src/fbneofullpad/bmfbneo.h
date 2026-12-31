/*
 * bmfbneo.h - FBNeoFullPad bare-metal Full FinalBurn Neo definitions.
 *
 * FBNeoFullPad - Bare-metal Full FinalBurn Neo emulator for Raspberry Pi 5
 * with native GPIO joysticks, RP2040-Zero UART3 4-paddle support, and full
 * 4-player USB gamepad support. Part of the RPIMultiEmu project.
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

#ifndef FBNEOFULLPAD_BMFBNEO_H_
#define FBNEOFULLPAD_BMFBNEO_H_

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FBNEOFULLPAD_MAX_W 640
#define FBNEOFULLPAD_MAX_H 480

#define FBNEOFULLPAD_OSD_W 320
#define FBNEOFULLPAD_OSD_H 240

/* Vertical / TATE rotation modes */
#define BMFBP_TATE_OFF 0 /* Normal horizontal TV: auto-rotate vertical games upright */
#define BMFBP_TATE_CW  1 /* TATE monitor rotated 90 deg CW (unrotated raw vertical) */
#define BMFBP_TATE_CCW 2 /* TATE monitor rotated 90 deg CCW (180 deg flip) */

/* Neo Geo system mode */
#define BMFBP_NEO_MVS     0 /* MVS Arcade (Europe) */
#define BMFBP_NEO_AES     1 /* AES Home Console */
#define BMFBP_NEO_UNIBIOS 2 /* Universe BIOS */

/* Per-port GPIO DE-9 controller modes (identical to BM800Pad / BM2600Pad) */
#define BMFBP_GPIO_JOYSTICK 0
#define BMFBP_GPIO_PADDLES  1
#define BMFBP_GPIO_AUTO     2

/* How active GPIO paddles route into FBNeo's libretro input API */
#define BMFBP_PADDLE_ROUTE_AUTO   0 /* Auto-select Mouse (ball only) if game supports it, else Analog */
#define BMFBP_PADDLE_ROUTE_MOUSE  1 /* Prefer Mouse / Spinner relative deltas */
#define BMFBP_PADDLE_ROUTE_ANALOG 2 /* Prefer Analog Stick X / Pointer absolute position */

/* Paddle sensitivity (full 0..228 POT travel reflected in-game; uses
 * authentic/wide config keys for SD card compatibility) */
#define BMFBP_PADDLE_RANGE_NORMAL 0 /* authentic: 1.0x sensitivity (baseline) */
#define BMFBP_PADDLE_RANGE_WIDE   1 /* wide:      1.35x sensitivity (less knob turn) */

/* Vertical screen scale / TV overscan compensation percent (70..100%) */
#define BMFBP_SCREEN_SCALE_MIN 70
#define BMFBP_SCREEN_SCALE_MAX 100
#define BMFBP_SCREEN_SCALE_DEF 100

struct fbneofullpad_config {
	int tate_mode;
	int neogeo_mode;
	int diag_input;     /* 0 = None, 1 = Hold Start */
	int analog_speed;   /* FBNeo fbneo-analog-speed percent: 25..200 */
	int swap_ports;     /* 0 = Normal (J1=P1/P2, J2=P3/P4), 1 = Swap J1/J2 */
	int state_slot;     /* 0..9 */
	int joy_mode[2];    /* BMFBP_GPIO_JOYSTICK / PADDLES / AUTO */
	int paddle_route;   /* BMFBP_PADDLE_ROUTE_* */
	int paddle_range;   /* BMFBP_PADDLE_RANGE_* */
	int paddle_invert;  /* 0 = Normal (CW=Right), 1 = Inverted */
	int screen_scale;   /* Screen scale / overscan percent: 70..100 */
};

extern struct fbneofullpad_config bmfbf_cfg;

void fbneofullpad_main(void);

int fbneofullpad_load_rom(const char *path);
void fbneofullpad_reset(void);
int fbneofullpad_save_state(int slot);
int fbneofullpad_load_state(int slot);
int fbneofullpad_is_loaded(void);
const char *fbneofullpad_get_rom_name(void);
void fbneofullpad_get_status(char *buf, int len);
const char *fbneofullpad_port_device_desc(int port);
void fbneofullpad_apply_controller_modes(void);
void fbneofullpad_apply_video_scale(void);
void fbneofullpad_show_toast(const char *msg);
void fbneofullpad_mark_options_dirty(void);
void fbneofullpad_set_osd_mode(int active);
int fbneofullpad_config_save(void);
int fbneofullpad_config_save_global(void);
int fbneofullpad_game_config_is_active(void);
int fbneofullpad_game_config_save(void);
int fbneofullpad_game_config_reset(void);

#ifdef __cplusplus
}
#endif

#endif /* FBNEOFULLPAD_BMFBNEO_H_ */
