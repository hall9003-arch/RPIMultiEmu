/*
 * input.cpp - keyboard, USB gamepad, mouse paddle, GPIO joystick, and
 * RP2040-Zero UART3 4-paddle input for BM2600Pad.
 *
 * BM2600Pad - Bare-metal Atari 2600 emulator for Raspberry Pi 5 (RPIMultiEmu)
 * Powered by Stella (GPL-2.0)
 *
 * Hardware pin mapping (exact BM800Pad Dual DE-9 wiring):
 *   DE-9 Port 1 (J1):
 *     Pin 1 (Up)    -> GPIO 17 (Pin 11) : Joystick 1 Up
 *     Pin 2 (Down)  -> GPIO 18 (Pin 12) : Joystick 1 Down
 *     Pin 3 (Left)  -> GPIO 27 (Pin 13) : Joystick 1 Left  / Paddle 1A (P0) Fire
 *     Pin 4 (Right) -> GPIO 22 (Pin 15) : Joystick 1 Right / Paddle 1B (P1) Fire
 *     Pin 6 (Fire)  -> GPIO 23 (Pin 16) : Joystick 1 Fire
 *     Pin 9 (POT0)  -> RP2040 GP26/ADC0 : Paddle 1A (P0) Wiper -> INPT0
 *     Pin 5 (POT1)  -> RP2040 GP27/ADC1 : Paddle 1B (P1) Wiper -> INPT1
 *
 *   DE-9 Port 2 (J2):
 *     Pin 1 (Up)    -> GPIO  5 (Pin 29) : Joystick 2 Up
 *     Pin 2 (Down)  -> GPIO  6 (Pin 31) : Joystick 2 Down
 *     Pin 3 (Left)  -> GPIO 12 (Pin 32) : Joystick 2 Left  / Paddle 2A (P2) Fire
 *     Pin 4 (Right) -> GPIO 13 (Pin 33) : Joystick 2 Right / Paddle 2B (P3) Fire
 *     Pin 6 (Fire)  -> GPIO 19 (Pin 35) : Joystick 2 Fire
 *     Pin 9 (POT2)  -> RP2040 GP28/ADC2 : Paddle 2A (P2) Wiper -> INPT2
 *     Pin 5 (POT3)  -> RP2040 GP29/ADC3 : Paddle 2B (P3) Wiper -> INPT3
 *
 * Paddle fire buttons (matching BM800Pad Dual DE-9 wiring & real CX30 hardware):
 *   DE-9 Pin 3 (Left,  GPIO 27/12) -> Paddle A (0 / 2) Fire
 *   DE-9 Pin 4 (Right, GPIO 22/13) -> Paddle B (1 / 3) Fire
 */

#include "input.h"
#include "bm2600.h"
#include "../host.h"
#include "../usb_hid_keys.h"

#include "Console.hxx"
#include "Control.hxx"
#include "Event.hxx"
#include "OSystem.hxx"
#include "Paddles.hxx"

#include <stdlib.h>
#include <string.h>

static int prev_pad_combo = 0;
static int prev_pad_home  = 0;
static int prev_pad_qs    = 0;
static int prev_pad_ql    = 0;

static enum bm2600_nav held_nav = BM26_NAV_NONE;
static double held_since  = 0.0;
static double last_repeat = 0.0;

static const double NAV_REPEAT_DELAY = 0.35;
static const double NAV_REPEAT_RATE  = 0.08;

/* BM800Pad-identical GPIO Joystick/Paddle Auto-Detection state.
 * DE-9 pins 1 (Up), 2 (Down), and 6 (Fire) are physically unconnected on
 * Atari CX30 paddles, so activity on any of them proves a joystick is
 * connected even if the RP2040 reports a non-0xFF reading (e.g. older
 * firmware, ADC noise, or a 7800/Sega joystick driving Pin 5/9). */
#define GPIO_JOY_ONLY_MASK     (HOST_JOY_UP | HOST_JOY_DOWN | HOST_JOY_FIRE)
#define GPIO_PADDLE_WAKE_DELTA 8

static int gpio_auto_joy_override[2] = {0, 0};
static int gpio_auto_snap[2][2]      = {{-1, -1}, {-1, -1}};
static int gpio_auto_prev_present[2] = {0, 0};
static int gpio_auto_prev_joy_only[2] = {0, 0};

void bm2600_input_init(void)
{
	for (int p = 0; p < 2; p++) {
		gpio_auto_joy_override[p] = 0;
		gpio_auto_snap[p][0] = -1;
		gpio_auto_snap[p][1] = -1;
		gpio_auto_prev_present[p] = 0;
		gpio_auto_prev_joy_only[p] = 0;
	}
	bm2600_input_flush();
}

void bm2600_input_flush(void)
{
	int usage, pressed;
	while (host_key_event(&usage, &pressed))
		;
	prev_pad_combo = 1;
	prev_pad_home  = 1;
	prev_pad_qs    = 1;
	prev_pad_ql    = 1;
	held_nav       = BM26_NAV_NONE;
	held_since     = 0.0;
	last_repeat    = 0.0;
}

void bm2600_gpio_auto_reset(int port)
{
	if (port >= 0 && port < 2)
		gpio_auto_joy_override[port] = 0;
}

int bm2600_gpio_paddle_present(int port)
{
	if (port < 0 || port > 1)
		return 0;
	return host_gpio_paddle(port, 0) >= 0 || host_gpio_paddle(port, 1) >= 0;
}

void bm2600_gpio_auto_update(void)
{
	for (int port = 0; port < 2; port++) {
		int p0 = host_gpio_paddle(port, 0);
		int p1 = host_gpio_paddle(port, 1);
		int present = (p0 >= 0 || p1 >= 0);
		int joy_only = (host_gpio_joystick(port) & GPIO_JOY_ONLY_MASK) != 0;

		if (bm26_cfg.joy_mode[port] != BM26_GPIO_AUTO) {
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

int bm2600_gpio_port_paddles(int port)
{
	if (port < 0 || port > 1)
		return 0;
	if (bm26_cfg.joy_mode[port] == BM26_GPIO_PADDLES)
		return 1;
	if (bm26_cfg.joy_mode[port] == BM26_GPIO_AUTO)
		return bm2600_gpio_paddle_present(port) && !gpio_auto_joy_override[port];
	return 0;
}

int32_t bm2600_pot_to_ohms(int pot, int range_mode)
{
	if (pot < 0)
		return -1;
	if (pot > 228)
		pot = 228;

	int64_t max_ohm = 1000000; /* Authentic 1.0 MOhm Atari 2600 CX30 pot */
	if (range_mode == BM26_PADDLE_RANGE_1M4)
		max_ohm = 1400000;     /* Wide / Stelladaptor 1.4 MOhm range */
	else if (range_mode == BM26_PADDLE_RANGE_850K)
		max_ohm = 850000;      /* Tight 850 kOhm range */

	return (int32_t)((pot * max_ohm + 114) / 228);
}

struct joy_state {
	int up, down, left, right;
	int fire, fire5;
};

static void merge_pad_joy(int pad, int is_genesis, struct joy_state *j)
{
	if (pad < 0)
		return;
	if (pad & HOST_PAD_UP)    j->up = 1;
	if (pad & HOST_PAD_DOWN)  j->down = 1;
	if (pad & HOST_PAD_LEFT)  j->left = 1;
	if (pad & HOST_PAD_RIGHT) j->right = 1;

	if (pad & HOST_PAD_A)
		j->fire = 1;
	if (pad & HOST_PAD_B) {
		if (is_genesis)
			j->fire5 = 1;
		else
			j->fire = 1;
	}
}

static void merge_gpio_joy(int gpio, struct joy_state *j)
{
	if (gpio & HOST_JOY_UP)    j->up = 1;
	if (gpio & HOST_JOY_DOWN)  j->down = 1;
	if (gpio & HOST_JOY_LEFT)  j->left = 1;
	if (gpio & HOST_JOY_RIGHT) j->right = 1;
	if (gpio & HOST_JOY_FIRE)  j->fire = 1;
}

enum bm2600_hotkey bm2600_input_poll_game(OSystem *osystem, Console *console,
                                          int pulse_reset, int pulse_select)
{
	enum bm2600_hotkey hk = BM26_HK_NONE;
	int usage, pressed;
	int p1 = bm26_cfg.swap_ports ? 1 : 0;
	int p2 = bm26_cfg.swap_ports ? 0 : 1;

	bm2600_gpio_auto_update();

	while (host_key_event(&usage, &pressed)) {
		if (!pressed)
			continue;
		switch (usage) {
		case K_F1:
		case K_ESCAPE:
			hk = BM26_HK_MENU;
			break;
		case K_F4:
			hk = BM26_HK_TOGGLE_COLOR;
			break;
		case K_F5:
			hk = BM26_HK_TOGGLE_LEFT_DIFF;
			break;
		case K_F6:
			hk = BM26_HK_TOGGLE_RIGHT_DIFF;
			break;
		case K_F7:
			hk = BM26_HK_QUICK_SAVE;
			break;
		case K_F8:
			hk = BM26_HK_QUICK_LOAD;
			break;
		case K_F12:
			hk = BM26_HK_HARD_RESET;
			break;
		case K_POWER:
			hk = BM26_HK_POWER_OFF;
			break;
		default:
			break;
		}
	}

	if (!osystem || !console)
		return hk;

	Controller &lctrl = console->controller(Controller::Left);
	Controller &rctrl = console->controller(Controller::Right);
	Controller::Type ltype = lctrl.type();
	Controller::Type rtype = rctrl.type();
	int is_gen[2] = {
		(ltype == Controller::Genesis || ltype == Controller::BoosterGrip),
		(rtype == Controller::Genesis || rtype == Controller::BoosterGrip)
	};

	struct joy_state j[2];
	memset(j, 0, sizeof(j));

	/* Keyboard Player 1: Arrows + Z / LCtrl / Space (Fire) + X / LAlt (Fire2). */
	if (host_key_down(K_UP))    j[p1].up = 1;
	if (host_key_down(K_DOWN))  j[p1].down = 1;
	if (host_key_down(K_LEFT))  j[p1].left = 1;
	if (host_key_down(K_RIGHT)) j[p1].right = 1;
	if (host_key_down(K_LETTER('z')) || host_key_down(K_LCTRL) || host_key_down(K_SPACE))
		j[p1].fire = 1;
	if (host_key_down(K_LETTER('x')) || host_key_down(K_LALT)) {
		if (is_gen[p1]) j[p1].fire5 = 1;
		else j[p1].fire = 1;
	}

	/* Keyboard Player 2: WASD + F / G. */
	if (host_key_down(K_LETTER('w'))) j[p2].up = 1;
	if (host_key_down(K_LETTER('s'))) j[p2].down = 1;
	if (host_key_down(K_LETTER('a'))) j[p2].left = 1;
	if (host_key_down(K_LETTER('d'))) j[p2].right = 1;
	if (host_key_down(K_LETTER('f'))) j[p2].fire = 1;
	if (host_key_down(K_LETTER('g'))) {
		if (is_gen[p2]) j[p2].fire5 = 1;
		else j[p2].fire = 1;
	}

	/* Console switches from keyboard & OSD pulses. */
	int con_reset  = pulse_reset  || host_key_down(K_F2);
	int con_select = pulse_select || host_key_down(K_F3);

	/* USB Gamepads. */
	int pad0 = host_pad_state(0);
	int pad1 = host_pad_state(1);

	if (pad0 >= 0) {
		int sel   = (pad0 & HOST_PAD_SELECT) != 0;
		int st    = (pad0 & HOST_PAD_START) != 0;
		int combo = sel && st;
		int home  = (pad0 & HOST_PAD_HOME) != 0;
		int qs    = sel && ((pad0 & HOST_PAD_R) != 0);
		int ql    = sel && ((pad0 & HOST_PAD_L) != 0);

		if ((combo && !prev_pad_combo) || (home && !prev_pad_home))
			hk = BM26_HK_MENU;
		else if (qs && !prev_pad_qs)
			hk = BM26_HK_QUICK_SAVE;
		else if (ql && !prev_pad_ql)
			hk = BM26_HK_QUICK_LOAD;

		prev_pad_combo = combo;
		prev_pad_home  = home;
		prev_pad_qs    = qs;
		prev_pad_ql    = ql;

		if (st && !sel)
			con_reset = 1;
		if (sel && !st && !(pad0 & (HOST_PAD_L | HOST_PAD_R)))
			con_select = 1;

		merge_pad_joy(pad0, is_gen[p1], &j[p1]);
	} else {
		prev_pad_combo = 0;
		prev_pad_home  = 0;
		prev_pad_qs    = 0;
		prev_pad_ql    = 0;
	}

	if (pad1 >= 0)
		merge_pad_joy(pad1, is_gen[p2], &j[p2]);

	/* GPIO DE-9 Ports 1 & 2 (exact BM800Pad pinout + RP2040 UART3 paddles). */
	int jack_gpio_paddles[2] = {0, 0};
	int pfire[4] = {0, 0, 0, 0};
	int gpio_port_for_jack[2] = {
		bm26_cfg.swap_ports ? 1 : 0,
		bm26_cfg.swap_ports ? 0 : 1
	};

	for (int jack = 0; jack < 2; jack++) {
		int gp = gpio_port_for_jack[jack];
		int gpio = host_gpio_joystick(gp);
		int is_pad_mode = bm2600_gpio_port_paddles(gp);
		Controller &ctrl = (jack == 0) ? lctrl : rctrl;

		if (is_pad_mode) {
			/* Paddle fire buttons on shared DE-9 Left/Right lines (matching BM800Pad):
			 *   Pin 3 (Left,  GPIO 27/12) = Paddle A (0 / 2) Fire
			 *   Pin 4 (Right, GPIO 22/13) = Paddle B (1 / 3) Fire */
			if (gpio & HOST_JOY_LEFT)
				pfire[jack * 2 + 0] = 1;
			if (gpio & HOST_JOY_RIGHT)
				pfire[jack * 2 + 1] = 1;

			if (ctrl.type() == Controller::Paddles) {
				int pot0 = host_gpio_paddle(gp, 0);
				int pot1 = host_gpio_paddle(gp, 1);
				int32_t res0 = bm2600_pot_to_ohms(pot0, bm26_cfg.paddle_range);
				int32_t res1 = bm2600_pot_to_ohms(pot1, bm26_cfg.paddle_range);
				static_cast<Paddles &>(ctrl).setDirectResistance(res0, res1, true);
				jack_gpio_paddles[jack] = 1;
			}
		} else {
			merge_gpio_joy(gpio, &j[jack]);
			if (ctrl.type() == Controller::Paddles)
				static_cast<Paddles &>(ctrl).setDirectResistance(-1, -1, false);
		}
	}

	/* Apply combined inputs to Stella's Event table. */
	Event &ev = osystem->eventHandler().event();

	ev.set(Event::JoystickZeroUp,    j[0].up);
	ev.set(Event::JoystickZeroDown,  j[0].down);
	ev.set(Event::JoystickZeroLeft,  j[0].left);
	ev.set(Event::JoystickZeroRight, j[0].right);
	ev.set(Event::JoystickZeroFire,  j[0].fire);
	ev.set(Event::JoystickZeroFire5, j[0].fire5);

	ev.set(Event::JoystickOneUp,     j[1].up);
	ev.set(Event::JoystickOneDown,   j[1].down);
	ev.set(Event::JoystickOneLeft,   j[1].left);
	ev.set(Event::JoystickOneRight,  j[1].right);
	ev.set(Event::JoystickOneFire,   j[1].fire);
	ev.set(Event::JoystickOneFire5,  j[1].fire5);

	/* Keep Stelladaptor axis events neutral so Joystick::update() never sees
	 * phantom deflections; real GPIO paddles use setDirectResistance() above. */
	ev.set(Event::SALeftAxis0Value,  0);
	ev.set(Event::SALeftAxis1Value,  0);
	ev.set(Event::SARightAxis0Value, 0);
	ev.set(Event::SARightAxis1Value, 0);

	/* Paddle fire & digital fallback.
	 * When real GPIO paddles are active on a jack, suppress digital slew on
	 * that jack while merging GPIO paddle fire buttons cleanly. */
	if (jack_gpio_paddles[0]) {
		ev.set(Event::PaddleZeroIncrease, 0);
		ev.set(Event::PaddleZeroDecrease, 0);
		ev.set(Event::PaddleOneIncrease,  0);
		ev.set(Event::PaddleOneDecrease,  0);
		ev.set(Event::PaddleZeroFire, pfire[0] || j[0].fire);
		ev.set(Event::PaddleOneFire,  pfire[1]);
	} else {
		int p1_from_j1 = (rtype != Controller::Paddles);
		ev.set(Event::PaddleZeroIncrease, j[0].left);
		ev.set(Event::PaddleZeroDecrease, j[0].right);
		ev.set(Event::PaddleZeroFire,     j[0].fire);
		ev.set(Event::PaddleOneIncrease,  p1_from_j1 ? j[1].left  : 0);
		ev.set(Event::PaddleOneDecrease,  p1_from_j1 ? j[1].right : 0);
		ev.set(Event::PaddleOneFire,      p1_from_j1 ? j[1].fire  : 0);
	}

	if (jack_gpio_paddles[1]) {
		ev.set(Event::PaddleTwoIncrease,   0);
		ev.set(Event::PaddleTwoDecrease,   0);
		ev.set(Event::PaddleThreeIncrease, 0);
		ev.set(Event::PaddleThreeDecrease, 0);
		ev.set(Event::PaddleTwoFire,   pfire[2] || j[1].fire);
		ev.set(Event::PaddleThreeFire, pfire[3]);
	} else {
		ev.set(Event::PaddleTwoIncrease,   j[1].left);
		ev.set(Event::PaddleTwoDecrease,   j[1].right);
		ev.set(Event::PaddleTwoFire,       j[1].fire);
		ev.set(Event::PaddleThreeIncrease, 0);
		ev.set(Event::PaddleThreeDecrease, 0);
		ev.set(Event::PaddleThreeFire,     0);
	}

	/* USB Mouse -> Paddle 0 (horizontal axis + left click) when Port 1 is not
	 * driven by real GPIO paddles. */
	int dx = 0, dy = 0;
	unsigned mbtn = host_mouse(&dx, &dy);
	if (!jack_gpio_paddles[0]) {
		ev.set(Event::MouseAxisXValue, dx);
		ev.set(Event::MouseAxisYValue, dy);
		ev.set(Event::MouseButtonLeftValue,  (mbtn & HOST_MOUSE_LEFT) != 0);
		ev.set(Event::MouseButtonRightValue, (mbtn & HOST_MOUSE_RIGHT) != 0);
		if (mbtn & HOST_MOUSE_LEFT)
			ev.set(Event::PaddleZeroFire, 1);
	} else {
		ev.set(Event::MouseAxisXValue, 0);
		ev.set(Event::MouseAxisYValue, 0);
		ev.set(Event::MouseButtonLeftValue,  0);
		ev.set(Event::MouseButtonRightValue, 0);
	}

	/* Console switches. */
	ev.set(Event::ConsoleReset,      con_reset);
	ev.set(Event::ConsoleSelect,     con_select);
	ev.set(Event::ConsoleColor,      bm26_cfg.tv_color ? 1 : 0);
	ev.set(Event::ConsoleBlackWhite, bm26_cfg.tv_color ? 0 : 1);
	ev.set(Event::ConsoleLeftDiffB,  bm26_cfg.left_diff_b ? 1 : 0);
	ev.set(Event::ConsoleLeftDiffA,  bm26_cfg.left_diff_b ? 0 : 1);
	ev.set(Event::ConsoleRightDiffB, bm26_cfg.right_diff_b ? 1 : 0);
	ev.set(Event::ConsoleRightDiffA, bm26_cfg.right_diff_b ? 0 : 1);

	return hk;
}

static enum bm2600_nav poll_pad_gpio_nav_level(int test_mode)
{
	int pad = host_pad_state(0);

	if (pad >= 0) {
		int combo = (pad & (HOST_PAD_SELECT | HOST_PAD_START)) == (HOST_PAD_SELECT | HOST_PAD_START);
		if (combo || (pad & HOST_PAD_HOME)) return BM26_NAV_MENU;
		if (pad & HOST_PAD_B) return BM26_NAV_BACK;
		if (!test_mode) {
			if (pad & HOST_PAD_UP)    return BM26_NAV_UP;
			if (pad & HOST_PAD_DOWN)  return BM26_NAV_DOWN;
			if (pad & HOST_PAD_LEFT)  return BM26_NAV_LEFT;
			if (pad & HOST_PAD_RIGHT) return BM26_NAV_RIGHT;
			if (pad & HOST_PAD_A)     return BM26_NAV_OK;
			if (pad & HOST_PAD_L)     return BM26_NAV_PGUP;
			if (pad & HOST_PAD_R)     return BM26_NAV_PGDN;
		}
	}

	if (!test_mode) {
		int gpio = host_gpio_joystick(0);
		if (bm2600_gpio_port_paddles(0)) {
			/* In Paddle mode on Port 1: Pin 3 (Paddle A Fire) = OK,
			 * Pin 4 (Paddle B Fire) = Back. */
			if (gpio & HOST_JOY_LEFT)  return BM26_NAV_OK;
			if (gpio & HOST_JOY_RIGHT) return BM26_NAV_BACK;
		} else {
			if (gpio & HOST_JOY_UP)    return BM26_NAV_UP;
			if (gpio & HOST_JOY_DOWN)  return BM26_NAV_DOWN;
			if (gpio & HOST_JOY_LEFT)  return BM26_NAV_LEFT;
			if (gpio & HOST_JOY_RIGHT) return BM26_NAV_RIGHT;
			if (gpio & HOST_JOY_FIRE)  return BM26_NAV_OK;
		}
	}

	return BM26_NAV_NONE;
}

enum bm2600_nav bm2600_input_poll_nav(int test_mode)
{
	bm2600_gpio_auto_update();

	int usage, pressed;
	while (host_key_event(&usage, &pressed)) {
		if (!pressed)
			continue;
		switch (usage) {
		case K_UP:       return BM26_NAV_UP;
		case K_DOWN:     return BM26_NAV_DOWN;
		case K_LEFT:     return BM26_NAV_LEFT;
		case K_RIGHT:    return BM26_NAV_RIGHT;
		case K_RETURN:
		case K_KP_ENTER:
		case K_SPACE:
		case K_LETTER('z'):
			return BM26_NAV_OK;
		case K_BACKSPACE:
		case K_LETTER('x'):
			return BM26_NAV_BACK;
		case K_F1:
		case K_ESCAPE:
			return BM26_NAV_MENU;
		case K_PAGEUP:   return BM26_NAV_PGUP;
		case K_PAGEDOWN: return BM26_NAV_PGDN;
		case K_POWER:
			host_power_off();
			break;
		default:
			break;
		}
	}

	enum bm2600_nav level = poll_pad_gpio_nav_level(test_mode);
	double now = host_time();

	if (level == BM26_NAV_NONE) {
		held_nav = BM26_NAV_NONE;
		return BM26_NAV_NONE;
	}

	if (level != held_nav) {
		held_nav = level;
		held_since = now;
		last_repeat = now;
		return level;
	}

	if (level == BM26_NAV_UP || level == BM26_NAV_DOWN ||
	    level == BM26_NAV_LEFT || level == BM26_NAV_RIGHT ||
	    level == BM26_NAV_PGUP || level == BM26_NAV_PGDN) {
		if (now - held_since >= NAV_REPEAT_DELAY &&
		    now - last_repeat >= NAV_REPEAT_RATE) {
			last_repeat = now;
			return level;
		}
	}

	return BM26_NAV_NONE;
}
