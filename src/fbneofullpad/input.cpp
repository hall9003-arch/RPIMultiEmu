/*
 * input.cpp - FBNeoFullPad input driver:
 *   - Full 4-player USB gamepads (D-Pad, dual analog sticks, 6-button + L2/R2/L3/R3)
 *   - USB keyboards (P1 controls + P1/P2/P3/P4 Coin/Start + F1/F2/F3/F7/F8 hotkeys)
 *   - USB mice (relative X/Y + L/R/M buttons; fallback when GPIO Paddle 0 inactive)
 *   - RPi 4 / RPi 5 GPIO Dual DE-9 Joysticks (BM800Pad/BM2600Pad pinout + optional Fire 2)
 *   - RP2040-Zero UART3/UART4 4-Player Paddles (POT0..POT3 -> Players 1..4) with
 *     BM800Pad/BM2600Pad hot-plug Joystick/Paddle Auto-Detection!
 *
 * RPIMultiEmu - Bare-metal multi-system retro emulator for Raspberry Pi
 * Copyright (C) 2026 hall9003-arch <https://github.com/hall9003-arch/RPIMultiEmu>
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
 *
 * Hardware pin mapping (exact BM800Pad / BM2600Pad Dual DE-9 wiring):
 *   DE-9 Port 1 (J1):
 *     Pin 1 (Up)    -> GPIO 17 (Pin 11) : Joystick 1 Up
 *     Pin 2 (Down)  -> GPIO 18 (Pin 12) : Joystick 1 Down
 *     Pin 3 (Left)  -> GPIO 27 (Pin 13) : Joystick 1 Left  / Paddle 1A (P1) Fire
 *     Pin 4 (Right) -> GPIO 22 (Pin 15) : Joystick 1 Right / Paddle 1B (P2) Fire
 *     Pin 6 (Fire)  -> GPIO 23 (Pin 16) : Joystick 1 Fire 1
 *     (Opt. Fire 2) -> GPIO 24 (Pin 18) : Joystick 1 Fire 2 (active-low pull-up)
 *     Pin 9 (POT0)  -> RP2040 GP26/ADC0 : Paddle 1A (Player 1) Wiper
 *     Pin 5 (POT1)  -> RP2040 GP27/ADC1 : Paddle 1B (Player 2) Wiper
 *
 *   DE-9 Port 2 (J2):
 *     Pin 1 (Up)    -> GPIO  5 (Pin 29) : Joystick 2 Up
 *     Pin 2 (Down)  -> GPIO  6 (Pin 31) : Joystick 2 Down
 *     Pin 3 (Left)  -> GPIO 12 (Pin 32) : Joystick 2 Left  / Paddle 2A (P3) Fire
 *     Pin 4 (Right) -> GPIO 13 (Pin 33) : Joystick 2 Right / Paddle 2B (P4) Fire
 *     Pin 6 (Fire)  -> GPIO 19 (Pin 35) : Joystick 2 Fire 1
 *     (Opt. Fire 2) -> GPIO 26 (Pin 37) : Joystick 2 Fire 2 (active-low pull-up)
 *     Pin 9 (POT2)  -> RP2040 GP28/ADC2 : Paddle 2A (Player 3) Wiper
 *     Pin 5 (POT3)  -> RP2040 GP29/ADC3 : Paddle 2B (Player 4) Wiper
 */

#include "input.h"
#include "bmfbneo.h"
#include "../gamepad_profiles.h"
#include "../host.h"
#include "../usb_hid_keys.h"
#include "libretro.h"

#include <stdlib.h>
#include <string.h>

#define MOD_LCTRL  0x01
#define MOD_LSHIFT 0x02
#define MOD_LALT   0x04
#define MOD_RSHIFT 0x20

/* BM800Pad / BM2600Pad-identical GPIO Joystick/Paddle Auto-Detection state.
 * DE-9 pins 1 (Up), 2 (Down), and 6 (Fire) (plus optional Fire2) are physically
 * unconnected on Atari CX30 paddles, so activity on any of them proves a
 * joystick is connected even if the RP2040 reports a non-0xFF reading. */
#define GPIO_JOY_ONLY_MASK     (HOST_JOY_UP | HOST_JOY_DOWN | HOST_JOY_FIRE | HOST_JOY_FIRE2)
#define GPIO_PADDLE_WAKE_DELTA 8

static int gpio_auto_joy_override[2]  = { 0, 0 };
static int gpio_auto_snap[2][2]       = { { -1, -1 }, { -1, -1 } };
static int gpio_auto_prev_present[2]  = { 0, 0 };
static int gpio_auto_prev_joy_only[2] = { 0, 0 };

/* Per-player (P1..P4) merged input state for libretro queries */
static uint16_t pad_mask[4];
static int16_t  analog_lx[4];
static int16_t  analog_ly[4];
static int16_t  analog_rx[4];
static int16_t  analog_ry[4];

/* Per-player (P1..P4) GPIO paddle state */
static int     player_paddle_active[4];
static int     player_paddle_prev_pot[4];
static int     player_paddle_rem[4];
static int16_t player_paddle_analog[4];
static int16_t player_paddle_dx[4];
static int     player_paddle_fire[4];
static int     port_paddle_mode[4];

/* Physical USB mouse state (fallback on port 0 when GPIO Paddle 0 inactive) */
static int      usb_mouse_dx = 0;
static int      usb_mouse_dy = 0;
static unsigned usb_mouse_buttons = 0;

/* One-shot hotkey requests */
static int req_osd_toggle = 0;
static int req_quick_save = 0;
static int req_quick_load = 0;
static int req_reset = 0;

/* Virtual coin pulses triggered from OSD */
static int coin_inject_frames[4] = { 0, 0, 0, 0 };

/* Edge tracking for hotkeys and OSD navigation */
static int prev_pad[HOST_PADS];
static int prev_gpio[2];
static int prev_combo_osd = 0;
static int prev_combo_save = 0;
static int prev_combo_load = 0;

/* Key-repeat state for OSD navigation */
static enum fbneofullpad_nav held_nav = BMFBP_NAV_NONE;
static double held_since = 0.0;
static double last_repeat = 0.0;

static const double NAV_REPEAT_DELAY = 0.35;
static const double NAV_REPEAT_RATE  = 0.08;

static void reset_paddle_deltas(void)
{
	for (int p = 0; p < 4; p++) {
		player_paddle_prev_pot[p] = -1;
		player_paddle_rem[p] = 0;
		player_paddle_dx[p] = 0;
	}
}

void fbneofullpad_input_init(void)
{
	memset(pad_mask, 0, sizeof(pad_mask));
	memset(analog_lx, 0, sizeof(analog_lx));
	memset(analog_ly, 0, sizeof(analog_ly));
	memset(analog_rx, 0, sizeof(analog_rx));
	memset(analog_ry, 0, sizeof(analog_ry));
	memset(player_paddle_active, 0, sizeof(player_paddle_active));
	memset(player_paddle_analog, 0, sizeof(player_paddle_analog));
	memset(player_paddle_fire, 0, sizeof(player_paddle_fire));
	memset(port_paddle_mode, 0, sizeof(port_paddle_mode));
	reset_paddle_deltas();

	for (int p = 0; p < 2; p++) {
		gpio_auto_joy_override[p] = 0;
		gpio_auto_snap[p][0] = -1;
		gpio_auto_snap[p][1] = -1;
		gpio_auto_prev_present[p] = 0;
		gpio_auto_prev_joy_only[p] = 0;
	}

	memset(prev_pad, 0, sizeof(prev_pad));
	memset(prev_gpio, 0, sizeof(prev_gpio));
	memset(coin_inject_frames, 0, sizeof(coin_inject_frames));
	usb_mouse_dx = 0;
	usb_mouse_dy = 0;
	usb_mouse_buttons = 0;
	req_osd_toggle = 0;
	req_quick_save = 0;
	req_quick_load = 0;
	req_reset = 0;
	prev_combo_osd = 0;
	prev_combo_save = 0;
	prev_combo_load = 0;
	held_nav = BMFBP_NAV_NONE;
	held_since = 0.0;
	last_repeat = 0.0;
}

void fbneofullpad_input_flush(void)
{
	int usage, pressed;
	while (host_key_event(&usage, &pressed))
		;
	for (int i = 0; i < HOST_PADS; i++) {
		int st = host_pad_state(i);
		prev_pad[i] = st >= 0 ? st : 0;
	}
	prev_gpio[0] = host_gpio_joystick(0);
	prev_gpio[1] = host_gpio_joystick(1);
	prev_combo_osd = 1;
	prev_combo_save = 1;
	prev_combo_load = 1;
	held_nav = BMFBP_NAV_NONE;
	held_since = 0.0;
	last_repeat = 0.0;
	reset_paddle_deltas();
}

void fbneofullpad_gpio_auto_reset(int port)
{
	if (port >= 0 && port < 2)
		gpio_auto_joy_override[port] = 0;
}

int fbneofullpad_gpio_paddle_present(int port)
{
	if (port < 0 || port > 1)
		return 0;
	return host_gpio_paddle(port, 0) >= 0 || host_gpio_paddle(port, 1) >= 0;
}

void fbneofullpad_gpio_auto_update(void)
{
	for (int port = 0; port < 2; port++) {
		int p0 = host_gpio_paddle(port, 0);
		int p1 = host_gpio_paddle(port, 1);
		int present = (p0 >= 0 || p1 >= 0);
		int joy_only = (host_gpio_joystick(port) & GPIO_JOY_ONLY_MASK) != 0;

		if (bmfbf_cfg.joy_mode[port] != BMFBP_GPIO_AUTO) {
			gpio_auto_joy_override[port] = 0;
			gpio_auto_prev_present[port] = present;
			gpio_auto_prev_joy_only[port] = joy_only;
			continue;
		}

		if (!present) {
			gpio_auto_joy_override[port] = 0;
		} else if (!gpio_auto_prev_present[port]) {
			/* Hardware attach (0xFF -> present): enter Paddles mode. */
			gpio_auto_joy_override[port] = 0;
		} else if (joy_only && !gpio_auto_prev_joy_only[port]) {
			/* Joystick-only DE-9 line pressed: switch to Joystick and
			 * snapshot POT readings so turning a paddle later switches back. */
			gpio_auto_joy_override[port] = 1;
			gpio_auto_snap[port][0] = p0;
			gpio_auto_snap[port][1] = p1;
		} else if (gpio_auto_joy_override[port] && !joy_only) {
			int moved = (p0 >= 0 && gpio_auto_snap[port][0] >= 0 &&
			             abs(p0 - gpio_auto_snap[port][0]) >= GPIO_PADDLE_WAKE_DELTA) ||
			            (p1 >= 0 && gpio_auto_snap[port][1] >= 0 &&
			             abs(p1 - gpio_auto_snap[port][1]) >= GPIO_PADDLE_WAKE_DELTA) ||
			            (p0 >= 0 && gpio_auto_snap[port][0] < 0) ||
			            (p1 >= 0 && gpio_auto_snap[port][1] < 0);
			if (moved)
				gpio_auto_joy_override[port] = 0;
		}

		gpio_auto_prev_present[port] = present;
		gpio_auto_prev_joy_only[port] = joy_only;
	}
}

int fbneofullpad_gpio_port_paddles(int port)
{
	if (port < 0 || port > 1)
		return 0;
	if (bmfbf_cfg.joy_mode[port] == BMFBP_GPIO_PADDLES)
		return 1;
	if (bmfbf_cfg.joy_mode[port] == BMFBP_GPIO_AUTO)
		return fbneofullpad_gpio_paddle_present(port) && !gpio_auto_joy_override[port];
	return 0;
}

void fbneofullpad_input_set_port_paddle_mode(int player_port, int mode)
{
	if (player_port < 0 || player_port >= 4)
		return;
	if (mode < BMFBP_PORT_PADDLE_NONE || mode > BMFBP_PORT_PADDLE_ANALOG)
		mode = BMFBP_PORT_PADDLE_NONE;
	port_paddle_mode[player_port] = mode;
}

int fbneofullpad_input_get_port_paddle_mode(int player_port)
{
	if (player_port < 0 || player_port >= 4)
		return BMFBP_PORT_PADDLE_NONE;
	return port_paddle_mode[player_port];
}

void fbneofullpad_input_refresh_paddles(void)
{
	for (int p = 0; p < 4; p++)
		player_paddle_active[p] = 0;

	for (int logical_jack = 0; logical_jack < 2; logical_jack++) {
		int gp = bmfbf_cfg.swap_ports ? (1 - logical_jack) : logical_jack;
		if (!fbneofullpad_gpio_port_paddles(gp))
			continue;
		int pA = logical_jack * 2 + 0;
		int pB = logical_jack * 2 + 1;
		if (host_gpio_paddle(gp, 0) >= 0)
			player_paddle_active[pA] = 1;
		if (host_gpio_paddle(gp, 1) >= 0)
			player_paddle_active[pB] = 1;
	}
}

int fbneofullpad_player_paddle_active(int player_port)
{
	if (player_port < 0 || player_port >= 4)
		return 0;
	return player_paddle_active[player_port];
}

int16_t fbneofullpad_pot_to_analog(int pot, int range_mode, int invert)
{
	if (pot < 0)
		return 0;
	if (pot > 228)
		pot = 228;

	/* RP2040 POT encoding: 228 = full CCW (left, -32767), 114 = center (0),
	 * 0 = full CW (right, +32767). */
	int32_t centered = 114 - pot; /* -114 .. +114 */
	if (invert)
		centered = -centered;

	/* Sensitivity gain: 1.0x (baseline) uses 135% analog gain; 1.35x uses
	 * 182% (135 * 1.35) so less knob rotation achieves the same movement,
	 * while both modes reach full +/-32767 across the 0..228 POT range. */
	int32_t gain_pct = 135;
	if (range_mode == BMFBP_PADDLE_RANGE_WIDE)
		gain_pct = 182;

	int64_t scaled = ((int64_t)centered * 32767 * gain_pct) / (114 * 100);
	if (scaled > 32767) scaled = 32767;
	if (scaled < -32767) scaled = -32767;
	return (int16_t)scaled;
}

static int spinner_gain_pct(int range_mode)
{
	/* Relative mouse counts * 100 per POT step across the full 0..228 travel.
	 * Normal (1.0x): 3.75 counts/step (855 counts across 0..228).
	 * Wide   (1.35x): 5.06 counts/step (~1154 counts across 0..228), so the
	 * paddle requires less movement for the same in-game rotation. */
	if (range_mode == BMFBP_PADDLE_RANGE_WIDE)
		return 506;
	return 375;
}

void fbneofullpad_input_inject_coin(int player)
{
	if (player >= 0 && player < 4)
		coin_inject_frames[player] = 8;
}

static uint16_t map_usb_pad(int st, uint32_t ext_btns)
{
	uint16_t m = 0;
	if (st < 0)
		return 0;
	if (st & HOST_PAD_UP)     m |= (1u << RETRO_DEVICE_ID_JOYPAD_UP);
	if (st & HOST_PAD_DOWN)   m |= (1u << RETRO_DEVICE_ID_JOYPAD_DOWN);
	if (st & HOST_PAD_LEFT)   m |= (1u << RETRO_DEVICE_ID_JOYPAD_LEFT);
	if (st & HOST_PAD_RIGHT)  m |= (1u << RETRO_DEVICE_ID_JOYPAD_RIGHT);
	/* 6-button arcade / console layout */
	if (st & HOST_PAD_A)      m |= (1u << RETRO_DEVICE_ID_JOYPAD_B);
	if (st & HOST_PAD_B)      m |= (1u << RETRO_DEVICE_ID_JOYPAD_A);
	if (st & HOST_PAD_X)      m |= (1u << RETRO_DEVICE_ID_JOYPAD_Y);
	if (st & HOST_PAD_Y)      m |= (1u << RETRO_DEVICE_ID_JOYPAD_X);
	if (st & HOST_PAD_L)      m |= (1u << RETRO_DEVICE_ID_JOYPAD_L);
	if (st & HOST_PAD_R)      m |= (1u << RETRO_DEVICE_ID_JOYPAD_R);
	if (st & HOST_PAD_SELECT) m |= (1u << RETRO_DEVICE_ID_JOYPAD_SELECT);
	if (st & HOST_PAD_START)  m |= (1u << RETRO_DEVICE_ID_JOYPAD_START);
	/* Independent triggers & stick clicks (bits 8-11 of host_pad_buttons) */
	if (ext_btns & (1u << 8))  m |= (1u << RETRO_DEVICE_ID_JOYPAD_L2);
	if (ext_btns & (1u << 9))  m |= (1u << RETRO_DEVICE_ID_JOYPAD_R2);
	if (ext_btns & (1u << 10)) m |= (1u << RETRO_DEVICE_ID_JOYPAD_L3);
	if (ext_btns & (1u << 11)) m |= (1u << RETRO_DEVICE_ID_JOYPAD_R3);
	return m;
}

static int16_t normalize_usb_axis(const struct host_pad_axis *ax)
{
	if (!ax || ax->maximum <= ax->minimum)
		return 0;
	int64_t span = (int64_t)ax->maximum - (int64_t)ax->minimum;
	int64_t mid  = ((int64_t)ax->minimum + (int64_t)ax->maximum) / 2;
	int64_t half = span / 2;
	if (half <= 0)
		return 0;
	int64_t delta = (int64_t)ax->value - mid;
	/* 10% center deadzone to prevent thumbstick drift */
	if (delta > -half / 10 && delta < half / 10)
		return 0;
	int64_t scaled = (delta * 32767) / half;
	if (scaled > 32767) scaled = 32767;
	if (scaled < -32767) scaled = -32767;
	return (int16_t)scaled;
}

static uint16_t map_gpio_joy(int g)
{
	uint16_t m = 0;
	if (g & HOST_JOY_UP)    m |= (1u << RETRO_DEVICE_ID_JOYPAD_UP);
	if (g & HOST_JOY_DOWN)  m |= (1u << RETRO_DEVICE_ID_JOYPAD_DOWN);
	if (g & HOST_JOY_LEFT)  m |= (1u << RETRO_DEVICE_ID_JOYPAD_LEFT);
	if (g & HOST_JOY_RIGHT) m |= (1u << RETRO_DEVICE_ID_JOYPAD_RIGHT);
	if (g & HOST_JOY_FIRE)  m |= (1u << RETRO_DEVICE_ID_JOYPAD_B);
	if (g & HOST_JOY_FIRE2) m |= (1u << RETRO_DEVICE_ID_JOYPAD_A);
	return m;
}

void fbneofullpad_input_poll_frame(int osd_open)
{
	int usage, pressed;

	fbneofullpad_gpio_auto_update();

	if (!osd_open) {
		while (host_key_event(&usage, &pressed)) {
			if (!pressed)
				continue;
			if (usage == K_F1 || usage == K_ESCAPE)
				req_osd_toggle = 1;
			else if (usage == K_F3)
				req_reset = 1;
			else if (usage == K_F7)
				req_quick_save = 1;
			else if (usage == K_F8)
				req_quick_load = 1;
			else if (usage == K_POWER)
				host_power_off();
		}
	}

	/* Poll all 4 USB gamepads for hotkeys and button state */
	int raw_pad[HOST_PADS];
	int any_combo_osd = 0;
	int any_combo_save = 0;
	int any_combo_load = 0;

	for (int i = 0; i < HOST_PADS; i++) {
		raw_pad[i] = host_pad_state(i);
		int st = raw_pad[i];
		if (st >= 0) {
			int rising = st & ~prev_pad[i];
			if (!osd_open && (rising & HOST_PAD_HOME))
				req_osd_toggle = 1;
			if ((st & (HOST_PAD_SELECT | HOST_PAD_START)) == (HOST_PAD_SELECT | HOST_PAD_START))
				any_combo_osd = 1;
			if ((st & (HOST_PAD_SELECT | HOST_PAD_R)) == (HOST_PAD_SELECT | HOST_PAD_R))
				any_combo_save = 1;
			if ((st & (HOST_PAD_SELECT | HOST_PAD_L)) == (HOST_PAD_SELECT | HOST_PAD_L))
				any_combo_load = 1;
		}
		if (!osd_open)
			prev_pad[i] = st >= 0 ? st : 0;
	}

	if (!osd_open) {
		if (any_combo_osd && !prev_combo_osd)
			req_osd_toggle = 1;
		if (any_combo_save && !prev_combo_save)
			req_quick_save = 1;
		if (any_combo_load && !prev_combo_load)
			req_quick_load = 1;
	}
	prev_combo_osd = any_combo_osd;
	prev_combo_save = any_combo_save;
	prev_combo_load = any_combo_load;

	memset(pad_mask, 0, sizeof(pad_mask));
	memset(analog_lx, 0, sizeof(analog_lx));
	memset(analog_ly, 0, sizeof(analog_ly));
	memset(analog_rx, 0, sizeof(analog_rx));
	memset(analog_ry, 0, sizeof(analog_ry));

	if (osd_open) {
		usb_mouse_dx = 0;
		usb_mouse_dy = 0;
		usb_mouse_buttons = 0;
		for (int p = 0; p < 4; p++) {
			player_paddle_analog[p] = 0;
			player_paddle_dx[p] = 0;
			player_paddle_fire[p] = 0;
		}
		fbneofullpad_input_refresh_paddles();
		reset_paddle_deltas();
		return;
	}

	/* 1. Map all 4 USB gamepads -> Players 0..3 (buttons + dual analog sticks) */
	for (int i = 0; i < HOST_PADS; i++) {
		int p = i;
		if (bmfbf_cfg.swap_ports && i < 2)
			p = 1 - i;
		if (raw_pad[i] >= 0) {
			int st = raw_pad[i];
			uint32_t ext = host_pad_buttons(i);
			/* Suppress accidental Select+Start/L/R combo presses from reaching game */
			if ((st & HOST_PAD_SELECT) && (st & (HOST_PAD_START | HOST_PAD_L | HOST_PAD_R))) {
				st &= ~(HOST_PAD_SELECT | HOST_PAD_START | HOST_PAD_L | HOST_PAD_R);
				ext &= ~((1u << 8) | (1u << 9));
			}
			pad_mask[p] |= map_usb_pad(st, ext);

			struct host_pad_input pi;
			if (host_pad_input(i, &pi)) {
				struct host_pad_info pinfo;
				int ax_lx = 0, ax_ly = 1, ax_rx = 2, ax_ry = 3;
				int has_right_stick = 1;
				if (host_pad_info(i, &pinfo) && !pinfo.known) {
					const struct bma_gamepad_profile *prof =
						BMA_GamepadProfile(pinfo.usb_id, 0);
					ax_lx = prof->axis_x;
					ax_ly = prof->axis_y;
					has_right_stick = 0;
				}
				if (ax_lx >= 0 && ax_lx < HOST_PAD_AXES && (pi.axis_mask & (1u << ax_lx)))
					analog_lx[p] = normalize_usb_axis(&pi.axes[ax_lx]);
				if (ax_ly >= 0 && ax_ly < HOST_PAD_AXES && (pi.axis_mask & (1u << ax_ly)))
					analog_ly[p] = normalize_usb_axis(&pi.axes[ax_ly]);
				if (has_right_stick) {
					if (pi.axis_mask & (1u << ax_rx))
						analog_rx[p] = normalize_usb_axis(&pi.axes[ax_rx]);
					if (pi.axis_mask & (1u << ax_ry))
						analog_ry[p] = normalize_usb_axis(&pi.axes[ax_ry]);
				}
			}
		}
	}

	/* 2. Map RPi 5 GPIO Dual DE-9 Ports 1 & 2 (Joysticks OR 4-Player Paddles) */
	int gain = spinner_gain_pct(bmfbf_cfg.paddle_range);
	for (int p = 0; p < 4; p++) {
		player_paddle_active[p] = 0;
		player_paddle_analog[p] = 0;
		player_paddle_dx[p] = 0;
		player_paddle_fire[p] = 0;
	}

	for (int logical_jack = 0; logical_jack < 2; logical_jack++) {
		int gp = bmfbf_cfg.swap_ports ? (1 - logical_jack) : logical_jack;
		int gpio = host_gpio_joystick(gp);
		int is_pad_mode = fbneofullpad_gpio_port_paddles(gp);

		if (is_pad_mode) {
			/* Port pair -> 2 players:
			 *   Logical Jack 0 (J1) -> Player 1 (port 0) & Player 2 (port 1)
			 *   Logical Jack 1 (J2) -> Player 3 (port 2) & Player 4 (port 3)
			 * Shared DE-9 Left/Right lines act strictly as Paddle A / B Fire:
			 *   Pin 3 (Left,  GPIO 27/12) -> Paddle A Fire
			 *   Pin 4 (Right, GPIO 22/13) -> Paddle B Fire */
			int pA = logical_jack * 2 + 0;
			int pB = logical_jack * 2 + 1;
			int fireA = (gpio & HOST_JOY_LEFT)  != 0;
			int fireB = (gpio & HOST_JOY_RIGHT) != 0;

			if (fireA) {
				pad_mask[pA] |= (1u << RETRO_DEVICE_ID_JOYPAD_B);
				player_paddle_fire[pA] = 1;
			}
			if (fireB) {
				pad_mask[pB] |= (1u << RETRO_DEVICE_ID_JOYPAD_B);
				player_paddle_fire[pB] = 1;
			}

			int pots[2] = { host_gpio_paddle(gp, 0), host_gpio_paddle(gp, 1) };
			int players[2] = { pA, pB };

			for (int ch = 0; ch < 2; ch++) {
				int pl = players[ch];
				int pot = pots[ch];
				if (pot >= 0) {
					if (pot > 228) pot = 228;
					player_paddle_active[pl] = 1;
					player_paddle_analog[pl] = fbneofullpad_pot_to_analog(
						pot, bmfbf_cfg.paddle_range, bmfbf_cfg.paddle_invert);

					if (player_paddle_prev_pot[pl] < 0) {
						/* First frame after attach/resume: anchor with zero jump */
						player_paddle_prev_pot[pl] = pot;
						player_paddle_rem[pl] = 0;
						player_paddle_dx[pl] = 0;
					} else {
						/* Turning CW lowers POT -> positive X (right) */
						int dpot = player_paddle_prev_pot[pl] - pot;
						if (bmfbf_cfg.paddle_invert)
							dpot = -dpot;
						player_paddle_prev_pot[pl] = pot;
						int accum = dpot * gain + player_paddle_rem[pl];
						int dx = accum / 100;
						player_paddle_rem[pl] = accum % 100;
						if (dx > 32767) dx = 32767;
						if (dx < -32767) dx = -32767;
						player_paddle_dx[pl] = (int16_t)dx;
					}
				} else {
					player_paddle_prev_pot[pl] = -1;
					player_paddle_rem[pl] = 0;
					player_paddle_dx[pl] = 0;
				}
			}
		} else {
			/* Joystick mode on this DE-9 jack: maps to Player 1 (jack 0) or Player 2 (jack 1). */
			pad_mask[logical_jack] |= map_gpio_joy(gpio);
			int pA = logical_jack * 2 + 0;
			int pB = logical_jack * 2 + 1;
			player_paddle_prev_pot[pA] = -1;
			player_paddle_prev_pot[pB] = -1;
			player_paddle_rem[pA] = 0;
			player_paddle_rem[pB] = 0;
		}
	}

	/* 3. Map keyboard -> P1 (+ P2/P3/P4 Coin/Start) */
	int p1 = bmfbf_cfg.swap_ports ? 1 : 0;
	int p2 = bmfbf_cfg.swap_ports ? 0 : 1;
	unsigned mods = host_key_modifiers();

	if (host_key_down(K_UP))    pad_mask[p1] |= (1u << RETRO_DEVICE_ID_JOYPAD_UP);
	if (host_key_down(K_DOWN))  pad_mask[p1] |= (1u << RETRO_DEVICE_ID_JOYPAD_DOWN);
	if (host_key_down(K_LEFT))  pad_mask[p1] |= (1u << RETRO_DEVICE_ID_JOYPAD_LEFT);
	if (host_key_down(K_RIGHT)) pad_mask[p1] |= (1u << RETRO_DEVICE_ID_JOYPAD_RIGHT);

	if (host_key_down(K_LETTER('z')) || host_key_down(K_SPACE) || (mods & MOD_LCTRL))
		pad_mask[p1] |= (1u << RETRO_DEVICE_ID_JOYPAD_B);
	if (host_key_down(K_LETTER('x')) || (mods & MOD_LALT))
		pad_mask[p1] |= (1u << RETRO_DEVICE_ID_JOYPAD_A);
	if (host_key_down(K_LETTER('a')) || (mods & MOD_LSHIFT))
		pad_mask[p1] |= (1u << RETRO_DEVICE_ID_JOYPAD_Y);
	if (host_key_down(K_LETTER('s')))
		pad_mask[p1] |= (1u << RETRO_DEVICE_ID_JOYPAD_X);
	if (host_key_down(K_LETTER('q')))
		pad_mask[p1] |= (1u << RETRO_DEVICE_ID_JOYPAD_L);
	if (host_key_down(K_LETTER('w')))
		pad_mask[p1] |= (1u << RETRO_DEVICE_ID_JOYPAD_R);

	/* Arcade Coin (5/6/7/8) & Start (1/2/3/4) for full 4-player support */
	if (host_key_down(K_1 + 4) || (mods & MOD_RSHIFT))
		pad_mask[p1] |= (1u << RETRO_DEVICE_ID_JOYPAD_SELECT);
	if (host_key_down(K_1) || host_key_down(K_RETURN) || host_key_down(K_KP_ENTER))
		pad_mask[p1] |= (1u << RETRO_DEVICE_ID_JOYPAD_START);

	if (host_key_down(K_1 + 5)) pad_mask[p2] |= (1u << RETRO_DEVICE_ID_JOYPAD_SELECT);
	if (host_key_down(K_1 + 1)) pad_mask[p2] |= (1u << RETRO_DEVICE_ID_JOYPAD_START);
	if (host_key_down(K_1 + 6)) pad_mask[2]  |= (1u << RETRO_DEVICE_ID_JOYPAD_SELECT);
	if (host_key_down(K_1 + 2)) pad_mask[2]  |= (1u << RETRO_DEVICE_ID_JOYPAD_START);
	if (host_key_down(K_1 + 7)) pad_mask[3]  |= (1u << RETRO_DEVICE_ID_JOYPAD_SELECT);
	if (host_key_down(K_1 + 3)) pad_mask[3]  |= (1u << RETRO_DEVICE_ID_JOYPAD_START);

	/* F2 -> Service / Test button (FBNeo maps L3/R2 for service/diag) */
	if (host_key_down(K_F2))
		pad_mask[0] |= (1u << RETRO_DEVICE_ID_JOYPAD_L3) | (1u << RETRO_DEVICE_ID_JOYPAD_R2);

	/* OSD-injected coin pulse */
	for (int i = 0; i < 4; i++) {
		if (coin_inject_frames[i] > 0) {
			pad_mask[i] |= (1u << RETRO_DEVICE_ID_JOYPAD_SELECT);
			coin_inject_frames[i]--;
		}
	}

	/* 4. Poll physical USB mouse (used for trackball/spinner/lightgun fallback on P1) */
	usb_mouse_buttons = host_mouse(&usb_mouse_dx, &usb_mouse_dy);
}

int16_t fbneofullpad_input_state(unsigned port, unsigned device, unsigned index,
                                 unsigned id)
{
	unsigned base = device & RETRO_DEVICE_MASK;

	if (base == RETRO_DEVICE_JOYPAD) {
		if (port >= 4)
			return 0;
		if (id == RETRO_DEVICE_ID_JOYPAD_MASK)
			return (int16_t)pad_mask[port];
		if (id < 16)
			return (pad_mask[port] & (1u << id)) ? 1 : 0;
		return 0;
	}

	if (base == RETRO_DEVICE_MOUSE && port < 4) {
		if (player_paddle_active[port] &&
		    port_paddle_mode[port] == BMFBP_PORT_PADDLE_MOUSE) {
			switch (id) {
			case RETRO_DEVICE_ID_MOUSE_X:    return player_paddle_dx[port];
			case RETRO_DEVICE_ID_MOUSE_Y:    return 0;
			case RETRO_DEVICE_ID_MOUSE_LEFT: return player_paddle_fire[port] ? 1 : 0;
			default: return 0;
			}
		}
		/* Physical USB mouse fallback on Player 1 when GPIO Paddle 0 is not routed to Mouse */
		if (port == 0) {
			switch (id) {
			case RETRO_DEVICE_ID_MOUSE_X:      return (int16_t)usb_mouse_dx;
			case RETRO_DEVICE_ID_MOUSE_Y:      return (int16_t)usb_mouse_dy;
			case RETRO_DEVICE_ID_MOUSE_LEFT:   return (usb_mouse_buttons & HOST_MOUSE_LEFT) ? 1 : 0;
			case RETRO_DEVICE_ID_MOUSE_RIGHT:  return (usb_mouse_buttons & HOST_MOUSE_RIGHT) ? 1 : 0;
			case RETRO_DEVICE_ID_MOUSE_MIDDLE: return (usb_mouse_buttons & HOST_MOUSE_MIDDLE) ? 1 : 0;
			default: return 0;
			}
		}
		return 0;
	}

	if (base == RETRO_DEVICE_POINTER && port < 4) {
		if (player_paddle_active[port] &&
		    port_paddle_mode[port] == BMFBP_PORT_PADDLE_ANALOG) {
			switch (id) {
			case RETRO_DEVICE_ID_POINTER_X:       return player_paddle_analog[port];
			case RETRO_DEVICE_ID_POINTER_Y:       return 0;
			case RETRO_DEVICE_ID_POINTER_PRESSED: return player_paddle_fire[port] ? 1 : 0;
			default: return 0;
			}
		}
		return 0;
	}

	if (base == RETRO_DEVICE_ANALOG && port < 4) {
		if (index == RETRO_DEVICE_INDEX_ANALOG_LEFT) {
			if (id == RETRO_DEVICE_ID_ANALOG_X) {
				if (player_paddle_active[port] &&
				    port_paddle_mode[port] == BMFBP_PORT_PADDLE_ANALOG)
					return player_paddle_analog[port];
				if (analog_lx[port] != 0)
					return analog_lx[port];
				uint16_t m = pad_mask[port];
				if (m & (1u << RETRO_DEVICE_ID_JOYPAD_LEFT))  return -32767;
				if (m & (1u << RETRO_DEVICE_ID_JOYPAD_RIGHT)) return  32767;
				return 0;
			}
			if (id == RETRO_DEVICE_ID_ANALOG_Y) {
				if (analog_ly[port] != 0)
					return analog_ly[port];
				uint16_t m = pad_mask[port];
				if (m & (1u << RETRO_DEVICE_ID_JOYPAD_UP))   return -32767;
				if (m & (1u << RETRO_DEVICE_ID_JOYPAD_DOWN)) return  32767;
				return 0;
			}
		} else if (index == RETRO_DEVICE_INDEX_ANALOG_RIGHT) {
			if (id == RETRO_DEVICE_ID_ANALOG_X) return analog_rx[port];
			if (id == RETRO_DEVICE_ID_ANALOG_Y) return analog_ry[port];
		}
		return 0;
	}

	return 0;
}

int fbneofullpad_input_take_osd_toggle(void)
{
	int v = req_osd_toggle;
	req_osd_toggle = 0;
	return v;
}

int fbneofullpad_input_take_quick_save(void)
{
	int v = req_quick_save;
	req_quick_save = 0;
	return v;
}

int fbneofullpad_input_take_quick_load(void)
{
	int v = req_quick_load;
	req_quick_load = 0;
	return v;
}

int fbneofullpad_input_take_reset(void)
{
	int v = req_reset;
	req_reset = 0;
	return v;
}

static enum fbneofullpad_nav poll_pad_gpio_nav_level(int test_mode)
{
	/* Poll any connected USB gamepad (P1..P4) */
	for (int i = 0; i < HOST_PADS; i++) {
		int st = host_pad_state(i);
		if (st < 0)
			continue;
		int combo = (st & (HOST_PAD_SELECT | HOST_PAD_START)) == (HOST_PAD_SELECT | HOST_PAD_START);
		if (combo || (st & HOST_PAD_HOME)) return BMFBP_NAV_MENU;
		if (st & HOST_PAD_B) return BMFBP_NAV_BACK;
		if (!test_mode) {
			if (st & HOST_PAD_UP)    return BMFBP_NAV_UP;
			if (st & HOST_PAD_DOWN)  return BMFBP_NAV_DOWN;
			if (st & HOST_PAD_LEFT)  return BMFBP_NAV_LEFT;
			if (st & HOST_PAD_RIGHT) return BMFBP_NAV_RIGHT;
			if (st & HOST_PAD_A)     return BMFBP_NAV_ACCEPT;
			if (st & HOST_PAD_L)     return BMFBP_NAV_PGUP;
			if (st & HOST_PAD_R)     return BMFBP_NAV_PGDN;
		}
	}

	/* Poll GPIO Port 1 (disabled during Controller & Paddle Test screen) */
	if (!test_mode) {
		int gpio = host_gpio_joystick(0);
		if (fbneofullpad_gpio_port_paddles(0)) {
			/* In Paddle mode on Port 1: Pin 3 (Paddle A Fire) = OK,
			 * Pin 4 (Paddle B Fire) = Back. */
			if (gpio & HOST_JOY_LEFT)  return BMFBP_NAV_ACCEPT;
			if (gpio & HOST_JOY_RIGHT) return BMFBP_NAV_BACK;
		} else {
			if (gpio & HOST_JOY_UP)    return BMFBP_NAV_UP;
			if (gpio & HOST_JOY_DOWN)  return BMFBP_NAV_DOWN;
			if (gpio & HOST_JOY_LEFT)  return BMFBP_NAV_LEFT;
			if (gpio & HOST_JOY_RIGHT) return BMFBP_NAV_RIGHT;
			if (gpio & HOST_JOY_FIRE)  return BMFBP_NAV_ACCEPT;
			if (gpio & HOST_JOY_FIRE2) return BMFBP_NAV_BACK;
		}
	}

	return BMFBP_NAV_NONE;
}

enum fbneofullpad_nav fbneofullpad_input_poll_nav(int test_mode)
{
	fbneofullpad_gpio_auto_update();

	int usage, pressed;
	while (host_key_event(&usage, &pressed)) {
		if (!pressed)
			continue;
		switch (usage) {
		case K_UP:         return BMFBP_NAV_UP;
		case K_DOWN:       return BMFBP_NAV_DOWN;
		case K_LEFT:       return BMFBP_NAV_LEFT;
		case K_RIGHT:      return BMFBP_NAV_RIGHT;
		case K_RETURN:
		case K_KP_ENTER:
		case K_SPACE:
		case K_LETTER('z'):
			return BMFBP_NAV_ACCEPT;
		case K_BACKSPACE:
		case K_LETTER('x'):
			return BMFBP_NAV_BACK;
		case K_F1:
		case K_ESCAPE:
			return BMFBP_NAV_MENU;
		case K_PAGEUP:     return BMFBP_NAV_PGUP;
		case K_PAGEDOWN:   return BMFBP_NAV_PGDN;
		case K_POWER:
			host_power_off();
			break;
		default:
			break;
		}
	}

	enum fbneofullpad_nav level = poll_pad_gpio_nav_level(test_mode);
	double now = host_time();

	if (level == BMFBP_NAV_NONE) {
		held_nav = BMFBP_NAV_NONE;
		return BMFBP_NAV_NONE;
	}

	if (level != held_nav) {
		held_nav = level;
		held_since = now;
		last_repeat = now;
		return level;
	}

	if (level == BMFBP_NAV_UP || level == BMFBP_NAV_DOWN ||
	    level == BMFBP_NAV_LEFT || level == BMFBP_NAV_RIGHT ||
	    level == BMFBP_NAV_PGUP || level == BMFBP_NAV_PGDN) {
		if (now - held_since >= NAV_REPEAT_DELAY &&
		    now - last_repeat >= NAV_REPEAT_RATE) {
			last_repeat = now;
			return level;
		}
	}

	return BMFBP_NAV_NONE;
}
