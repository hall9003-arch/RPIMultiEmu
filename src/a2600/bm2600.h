/*
 * bm2600.h - shared state, configuration, and platform API for BM2600Pad.
 *
 * BM2600Pad - Bare-metal Atari 2600 emulator with GPIO joysticks & 4 paddles
 * for Raspberry Pi 5 (Pi 5, Pi 500, Pi 500+) in RPIMultiEmu.
 * Powered by Stella (Copyright (C) 1995-2014 Bradford W. Mott, Stephen Anthony,
 * and the Stella Team; GPL-2.0).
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

#ifndef BM2600_H_
#define BM2600_H_

#include <stdint.h>

/* Framebuffer matches V3D CRT shader limit (320x292); TIA 160px width is
 * horizontally doubled to 320px for crisp scanlines and OSD rendering. */
#define BM2600_FB_WIDTH  320
#define BM2600_FB_HEIGHT 292

#define BM2600_PAL_STANDARD 0
#define BM2600_PAL_Z26      1

/* Per-port GPIO DE-9 controller modes (matching BM800Pad joy1_mode / joy2_mode). */
#define BM26_GPIO_JOYSTICK 0
#define BM26_GPIO_PADDLES  1
#define BM26_GPIO_AUTO     2

/* Paddle resistance full-scale range (POT 0..228 -> 0..max_ohms). */
#define BM26_PADDLE_RANGE_1M   0  /* 1.0 MOhm: authentic Atari 2600 CX30 sweep */
#define BM26_PADDLE_RANGE_1M4  1  /* 1.4 MOhm: wide / Stelladaptor sweep       */
#define BM26_PADDLE_RANGE_850K 2  /* 850 kOhm: tight sweep                     */

struct bm2600_config {
	int palette;          /* 0 = Standard, 1 = Z26 */
	int tv_color;         /* 1 = Color, 0 = B&W */
	int left_diff_b;      /* 1 = B (Novice), 0 = A (Pro) */
	int right_diff_b;     /* 1 = B (Novice), 0 = A (Pro) */
	int swap_ports;       /* 0 = Normal, 1 = Swap P1/P2 */
	int state_slot;       /* 0..9 */
	int joy_mode[2];      /* BM26_GPIO_JOYSTICK / PADDLES / AUTO */
	int paddle_range;     /* BM26_PADDLE_RANGE_* */
};

extern struct bm2600_config bm26_cfg;

/* Cartridge and save-state management (implemented in platform.cpp). */
int bm2600_load_cart(const char *path);
void bm2600_reset_cart(void);
void bm2600_pulse_console_reset(void);
void bm2600_pulse_console_select(void);
int bm2600_save_state(int slot);
int bm2600_load_state(int slot);
int bm2600_save_config(void);
void bm2600_apply_palette(void);
void bm2600_apply_osd_palette(void);
void bm2600_apply_controller_modes(void);
void bm2600_show_toast(const char *message);

/* Status getters for OSD. */
int bm2600_is_cart_loaded(void);
const char *bm2600_cart_name(void);
const char *bm2600_cart_info(void);
const char *bm2600_cart_port_type(int port);
double bm2600_target_fps(void);
double bm2600_display_hz(void);
int bm2600_vsync_locked(void);

/* Entry point called by CKernel on core 1. */
#ifdef __cplusplus
extern "C" {
#endif
void bm2600_main(void);
#ifdef __cplusplus
}
#endif

#endif /* BM2600_H_ */
