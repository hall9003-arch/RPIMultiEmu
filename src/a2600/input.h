/*
 * input.h - keyboard, USB gamepad, mouse paddle, GPIO joystick, and
 * RP2040-Zero UART3 4-paddle input for BM2600Pad.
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

#ifndef BM2600_INPUT_H_
#define BM2600_INPUT_H_

#include <stdint.h>

class Console;
class OSystem;

enum bm2600_nav {
	BM26_NAV_NONE = 0,
	BM26_NAV_UP,
	BM26_NAV_DOWN,
	BM26_NAV_LEFT,
	BM26_NAV_RIGHT,
	BM26_NAV_OK,
	BM26_NAV_BACK,
	BM26_NAV_MENU,
	BM26_NAV_PGUP,
	BM26_NAV_PGDN
};

enum bm2600_hotkey {
	BM26_HK_NONE = 0,
	BM26_HK_MENU,
	BM26_HK_QUICK_SAVE,
	BM26_HK_QUICK_LOAD,
	BM26_HK_HARD_RESET,
	BM26_HK_TOGGLE_COLOR,
	BM26_HK_TOGGLE_LEFT_DIFF,
	BM26_HK_TOGGLE_RIGHT_DIFF,
	BM26_HK_POWER_OFF
};

void bm2600_input_init(void);
void bm2600_input_flush(void);

/* Updates BM800Pad-compatible per-port GPIO Joystick/Paddle auto-detection. */
void bm2600_gpio_auto_update(void);

/* Clears auto-detect joystick override on PORT (0 or 1), e.g. after mode change. */
void bm2600_gpio_auto_reset(int port);

/* Returns 1 if physical GPIO port PORT (0 or 1) is currently active in Paddles
 * mode (either manual BM26_GPIO_PADDLES or BM26_GPIO_AUTO with paddles detected
 * and not overridden by joystick-only pins). */
int bm2600_gpio_port_paddles(int port);

/* Returns 1 if RP2040-Zero currently reports at least one paddle on PORT (0 or 1). */
int bm2600_gpio_paddle_present(int port);

/* Returns the USB gamepad slot (0..HOST_PADS-1) dynamically assigned to
 * logical player PLAYER (0 or 1), or -1 if no USB gamepad has claimed it. */
int bm2600_usb_pad_for_player(int player);

/* Converts an RP2040 POT value (0..228, or -1 if absent) into Stella analog
 * resistance in Ohms (0..max_ohm, or -1 when absent). */
int32_t bm2600_pot_to_ohms(int pot, int range_mode);

/* Polls all input devices, updates Stella Event state (joysticks, 4 paddles,
 * console switches), and returns any triggered hotkey. */
enum bm2600_hotkey bm2600_input_poll_game(OSystem *osystem, Console *console,
                                          int pulse_reset, int pulse_select);

/* Polls debounced/auto-repeating navigation input for the OSD menu/browser.
 * When test_mode is non-zero, GPIO inputs are NOT consumed as navigation so
 * the Controller & Paddle Test screen can display live GPIO states freely. */
enum bm2600_nav bm2600_input_poll_nav(int test_mode);

#endif /* BM2600_INPUT_H_ */
