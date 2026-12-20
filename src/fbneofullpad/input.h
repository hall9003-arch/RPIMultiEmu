/*
 * input.h - FBNeoFullPad input mapping: 4 USB gamepads (buttons + dual analog),
 * keyboard, USB mouse, RPi 5 GPIO Dual DE-9 joysticks, and RP2040-Zero UART3
 * 4-player paddles with BM800Pad/BM2600Pad hot-plug auto-detection.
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

#ifndef FBNEOFULLPAD_INPUT_H_
#define FBNEOFULLPAD_INPUT_H_

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum fbneofullpad_nav {
	BMFBP_NAV_NONE = 0,
	BMFBP_NAV_UP,
	BMFBP_NAV_DOWN,
	BMFBP_NAV_LEFT,
	BMFBP_NAV_RIGHT,
	BMFBP_NAV_ACCEPT,
	BMFBP_NAV_BACK,
	BMFBP_NAV_MENU,
	BMFBP_NAV_PGUP,
	BMFBP_NAV_PGDN
};

void fbneofullpad_input_init(void);
void fbneofullpad_input_flush(void);
void fbneofullpad_input_poll_frame(int osd_open);

/* BM800Pad / BM2600Pad-compatible per-port GPIO Joystick/Paddle auto-detection */
void fbneofullpad_gpio_auto_update(void);
void fbneofullpad_gpio_auto_reset(int port);

/* Returns 1 if physical GPIO DE-9 port PORT (0 or 1) is active in Paddles mode */
int fbneofullpad_gpio_port_paddles(int port);

/* Returns 1 if RP2040-Zero currently reports at least one paddle on PORT (0 or 1) */
int fbneofullpad_gpio_paddle_present(int port);

/* Per-port resolved paddle routing mode set by platform.cpp based on the
 * loaded game's RETRO_ENVIRONMENT_SET_CONTROLLER_INFO capabilities and
 * bmfbf_cfg.paddle_route:
 *   NONE   - Standard digital joystick/gamepad game: paddles do not inject
 *            into RETRO_DEVICE_MOUSE / RETRO_DEVICE_ANALOG / POINTER so an
 *            off-center paddle knob never pulls Left/Right or overrides USB pads.
 *   MOUSE  - Spinner/trackball/paddle game (e.g. Warlords, Arkanoid) using
 *            FBNeo "Mouse (ball only)": paddles feed RETRO_DEVICE_MOUSE deltas
 *            only; RETRO_DEVICE_ANALOG remains USB gamepad / D-pad.
 *   ANALOG - Analog-capable game (or explicit Paddle Routing = Analog Axis):
 *            paddles feed RETRO_DEVICE_ANALOG Left X and RETRO_DEVICE_POINTER X. */
#define BMFBP_PORT_PADDLE_NONE   0
#define BMFBP_PORT_PADDLE_MOUSE  1
#define BMFBP_PORT_PADDLE_ANALOG 2

/* Sets the resolved paddle routing mode (BMFBP_PORT_PADDLE_*) for player PORT (0..3) */
void fbneofullpad_input_set_port_paddle_mode(int player_port, int mode);

/* Returns the resolved paddle routing mode (BMFBP_PORT_PADDLE_*) for player PORT (0..3) */
int fbneofullpad_input_get_port_paddle_mode(int player_port);

/* Refreshes player_paddle_active[] from current GPIO/RP2040 state (safe while OSD is open) */
void fbneofullpad_input_refresh_paddles(void);

/* Returns 1 if FBNeo player port (0..3) is currently driven by a physical GPIO paddle */
int fbneofullpad_player_paddle_active(int player_port);

/* Converts RP2040 POT value (0..228, or -1 if absent) to libretro analog [-32767..32767] */
int16_t fbneofullpad_pot_to_analog(int pot, int range_mode, int invert);

/* Libretro input query callback */
int16_t fbneofullpad_input_state(unsigned port, unsigned device, unsigned index,
                                 unsigned id);

/* One-shot hotkey requests polled by main loop */
int fbneofullpad_input_take_osd_toggle(void);
int fbneofullpad_input_take_quick_save(void);
int fbneofullpad_input_take_quick_load(void);
int fbneofullpad_input_take_reset(void);

/* Inject a virtual coin press (from OSD) for player 0..3 */
void fbneofullpad_input_inject_coin(int player);

/* OSD navigation poll. When test_mode is non-zero, GPIO inputs are NOT
 * consumed as navigation so the Live Controller & Paddle Test screen can
 * display all GPIO joystick and 4-paddle states freely. */
enum fbneofullpad_nav fbneofullpad_input_poll_nav(int test_mode);

#ifdef __cplusplus
}
#endif

#endif /* FBNEOFULLPAD_INPUT_H_ */
