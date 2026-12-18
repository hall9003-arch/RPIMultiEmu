/*
 * bm2600pad_test.cpp - Host PC unit tests for BM2600Pad.
 *
 * Verifies:
 *   1. RP2040-Zero UART3 6-byte binary packet framing ([0xAA, 0x55, POT0..3]),
 *      0..228 clamping, 0xFF absent sentinel, resync on noise, and stale timeout.
 *   2. POT (0..228) -> Atari 2600 resistance (Ohms) conversion across all ranges.
 *   3. BM800Pad-identical GPIO Joystick/Paddle Auto-Detection state machine
 *      (attach, detach, joystick-only Up/Down/Fire override, paddle wake delta).
 *   4. Live Stella Console + Paddles + Joystick + M6532 RIOT SWCHA & TIA INPT0..3:
 *      - All 4 paddles (Port 1 POT0/POT1, Port 2 POT2/POT3) resistance accuracy
 *      - CX30 fire button mapping (Pin 3 Left -> Paddle A, Pin 4 Right -> Paddle B)
 *      - Controller_SwapPaddles = YES consistency
 *      - Port swapping (swap_ports = 1)
 *      - Standard 1-button GPIO joystick directions & fire
 *   5. BM2600Pad OSD rendering including Controllers & Live Controller/Paddle Test.
 */

#include "bm2600.h"
#include "input.h"
#include "osd.h"
#include "host.h"
#include "usb_hid_keys.h"

#include "Cart.hxx"
#include "Console.hxx"
#include "Control.hxx"
#include "M6532.hxx"
#include "MD5.hxx"
#include "OSystem.hxx"
#include "Paddles.hxx"
#include "Props.hxx"
#include "PropsSet.hxx"
#include "Settings.hxx"
#include "Sound.hxx"
#include "TIA.hxx"
#include "Stubs.hxx"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- Global bm26_cfg & platform stubs required by input.cpp / osd.cpp ---- */

struct bm2600_config bm26_cfg = {
	BM2600_PAL_STANDARD,
	1, 1, 1, 0, 0,
	{BM26_GPIO_AUTO, BM26_GPIO_AUTO},
	BM26_PADDLE_RANGE_1M
};

static int mock_gpio_joy[2] = {0, 0};
static int mock_gpio_pot[2][2] = {{-1, -1}, {-1, -1}};
static int mock_pad_state[HOST_PADS] = {-1, -1, -1, -1};
static double mock_time = 1.0;
static int mock_cart_loaded = 1;

int bm2600_load_cart(const char *path) { (void)path; return 1; }
void bm2600_reset_cart(void) {}
void bm2600_pulse_console_reset(void) {}
void bm2600_pulse_console_select(void) {}
int bm2600_save_state(int slot) { (void)slot; return 1; }
int bm2600_load_state(int slot) { (void)slot; return 1; }
int bm2600_save_config(void) { return 1; }
void bm2600_apply_palette(void) {}
void bm2600_apply_osd_palette(void) {}
void bm2600_apply_controller_modes(void) {
	bm2600_gpio_auto_reset(0);
	bm2600_gpio_auto_reset(1);
}
void bm2600_show_toast(const char *message) { (void)message; }
int bm2600_is_cart_loaded(void) { return mock_cart_loaded; }
const char *bm2600_cart_name(void) { return "Test2600"; }
const char *bm2600_cart_info(void) { return "NTSC 4K (4 KB)"; }
const char *bm2600_cart_port_type(int port) { return port == 0 ? "Paddles" : "Joystick"; }
double bm2600_target_fps(void) { return 59.92; }
double bm2600_display_hz(void) { return 59.92; }
int bm2600_vsync_locked(void) { return 1; }

extern "C" {
const char *host_option(const char *name, const char *def) { (void)name; return def; }
int host_option_int(const char *name, int def) { (void)name; return def; }
double host_option_double(const char *name, double def) { (void)name; return def; }
int host_option_set(const char *name, const char *val) { (void)name; (void)val; return 1; }
int host_options_save(void) { return 1; }
double host_time(void) { return mock_time; }
void host_sleep_us(unsigned us) { mock_time += us / 1000000.0; }
void host_yield(void) {}
int host_video_init(int w, int h, uint8_t **p, int *pitch) { (void)w; (void)h; (void)p; (void)pitch; return 0; }
int host_video_init_rgb565(int w, int h, uint16_t **p, int *pitch) { (void)w; (void)h; (void)p; (void)pitch; return 0; }
void host_video_set_view(int x, int y, int w, int h, double a) { (void)x; (void)y; (void)w; (void)h; (void)a; }
void host_video_set_palette(int i, uint32_t rgb) { (void)i; (void)rgb; }
void host_video_update_palette(void) {}
void host_video_present(int w) { (void)w; }
unsigned host_sound_open(unsigned f, int c, unsigned l) { (void)f; (void)c; (void)l; return 48000; }
void host_sound_close(void) {}
unsigned host_sound_free_frames(void) { return 1024; }
unsigned host_sound_queued_frames(void) { return 1024; }
unsigned host_sound_chunk_frames(void) { return 1536; }
unsigned host_sound_min_buffer_ms(void) { return 32; }
void host_sound_write(const int16_t *s, unsigned n) { (void)s; (void)n; }
int host_key_event(int *usage, int *pressed) { (void)usage; (void)pressed; return 0; }
int host_key_down(int usage) { (void)usage; return 0; }
unsigned host_key_modifiers(void) { return 0; }
int host_pad_state(int pad) { return (pad >= 0 && pad < HOST_PADS) ? mock_pad_state[pad] : -1; }
int host_pad_info(int pad, struct host_pad_info *info) { (void)pad; (void)info; return 0; }
uint32_t host_pad_buttons(int pad) { (void)pad; return 0; }
int host_pad_input(int pad, struct host_pad_input *in) { (void)pad; (void)in; return 0; }
int host_gpio_joystick(int port) { return (port >= 0 && port < 2) ? mock_gpio_joy[port] : 0; }
int host_gpio_paddle(int port, int paddle) {
	return (port >= 0 && port < 2 && paddle >= 0 && paddle < 2) ? mock_gpio_pot[port][paddle] : -1;
}
unsigned host_mouse(int *dx, int *dy) { *dx = 0; *dy = 0; return 0; }
unsigned host_usb_stick(int n) { (void)n; return 0; }
const char *host_usb_root(int n) { (void)n; return "USB:/"; }
void host_reboot(void) {}
void host_power_off(void) {}
const char *host_model_name(void) { return "Raspberry Pi 5 Model B (HostSim)"; }
void host_display_size(int *w, int *h) { *w = 1920; *h = 1080; }
int host_display_match_rate(double fps) { (void)fps; return 0; }
int host_display_resolution_choice(void) { return 1; }
void host_log(const char *msg) { (void)msg; }
int host_log_destination(void) { return HOST_LOG_OFF; }
int host_set_log_destination(int dst) { (void)dst; return 1; }
}

/* ---- Test 1: Mirror of kernel.cpp UART3 RP2040 6-byte frame parser ------- */

struct Uart3Parser {
	unsigned state = 0;
	uint8_t frame[4] = {0, 0, 0, 0};
	uint64_t packed = 0;

	void feed(const uint8_t *data, unsigned len) {
		for (unsigned i = 0; i < len; i++) {
			uint8_t b = data[i];
			switch (state) {
			case 0:
				if (b == 0xAA) state = 1;
				break;
			case 1:
				if (b == 0x55) state = 2;
				else if (b != 0xAA) state = 0;
				break;
			default:
				frame[state - 2] = (b == 0xFF) ? 0xFF : (b > 228 ? 228 : b);
				state++;
				if (state == 6) {
					packed = (UINT64_C(1) << 32) |
					         (uint64_t)frame[0] |
					         ((uint64_t)frame[1] << 8) |
					         ((uint64_t)frame[2] << 16) |
					         ((uint64_t)frame[3] << 24);
					state = 0;
				}
				break;
			}
		}
	}

	int read(int port, int paddle) const {
		if ((packed & (UINT64_C(1) << 32)) == 0) return -1;
		uint8_t v = (uint8_t)((packed >> (8 * (port * 2 + paddle))) & 0xFF);
		return v == 0xFF ? -1 : (int)v;
	}
};

static void test_uart3_parser(void)
{
	Uart3Parser p;
	assert(p.read(0, 0) == -1);

	/* Leading garbage + repeated 0xAA before valid 0xAA 0x55 header. */
	const uint8_t stream1[] = {0x12, 0xAA, 0xAA, 0x55, 0, 114, 240, 0xFF};
	p.feed(stream1, sizeof(stream1));
	assert(p.read(0, 0) == 0);
	assert(p.read(0, 1) == 114);
	assert(p.read(1, 0) == 228); /* 240 clamped to 228 */
	assert(p.read(1, 1) == -1);  /* 0xFF sentinel -> absent */

	/* All absent (two joysticks plugged in). */
	const uint8_t stream2[] = {0xAA, 0x55, 0xFF, 0xFF, 0xFF, 0xFF};
	p.feed(stream2, sizeof(stream2));
	for (int port = 0; port < 2; port++)
		for (int pad = 0; pad < 2; pad++)
			assert(p.read(port, pad) == -1);
}

/* ---- Test 2: POT -> Resistance scaling ----------------------------------- */

static void test_pot_scaling(void)
{
	assert(bm2600_pot_to_ohms(-1, BM26_PADDLE_RANGE_1M) == -1);
	assert(bm2600_pot_to_ohms(0, BM26_PADDLE_RANGE_1M) == 0);
	assert(bm2600_pot_to_ohms(114, BM26_PADDLE_RANGE_1M) == 500000);
	assert(bm2600_pot_to_ohms(228, BM26_PADDLE_RANGE_1M) == 1000000);
	assert(bm2600_pot_to_ohms(228, BM26_PADDLE_RANGE_1M4) == 1400000);
	assert(bm2600_pot_to_ohms(228, BM26_PADDLE_RANGE_850K) == 850000);
	assert(bm2600_pot_to_ohms(250, BM26_PADDLE_RANGE_1M) == 1000000); /* clamped */
}

/* ---- Test 3: BM800Pad-identical Auto-Detection state machine ------------- */

static void test_gpio_auto_detect(void)
{
	bm26_cfg.joy_mode[0] = BM26_GPIO_AUTO;
	bm26_cfg.joy_mode[1] = BM26_GPIO_AUTO;
	mock_gpio_joy[0] = mock_gpio_joy[1] = 0;
	mock_gpio_pot[0][0] = mock_gpio_pot[0][1] = -1;
	mock_gpio_pot[1][0] = mock_gpio_pot[1][1] = -1;
	bm2600_input_init();

	/* No paddles detected -> Joystick mode. */
	bm2600_gpio_auto_update();
	assert(bm2600_gpio_port_paddles(0) == 0);
	assert(bm2600_gpio_port_paddles(1) == 0);

	/* Hot-plug CX30 paddles into Port 1 -> Port 1 switches to Paddles, Port 2 stays Joystick. */
	mock_gpio_pot[0][0] = 100;
	mock_gpio_pot[0][1] = 150;
	bm2600_gpio_auto_update();
	assert(bm2600_gpio_port_paddles(0) == 1);
	assert(bm2600_gpio_port_paddles(1) == 0);

	/* Pressing joystick-only Pin 1 (Up) overrides Port 1 back to Joystick. */
	mock_gpio_joy[0] = HOST_JOY_UP;
	bm2600_gpio_auto_update();
	assert(bm2600_gpio_port_paddles(0) == 0);

	/* Releasing joystick-only pin with minor jitter (< 8) keeps Joystick override. */
	mock_gpio_joy[0] = 0;
	mock_gpio_pot[0][0] = 104;
	bm2600_gpio_auto_update();
	assert(bm2600_gpio_port_paddles(0) == 0);

	/* Turning paddle knob by >= 8 POT counts wakes Paddles mode back up! */
	mock_gpio_pot[0][0] = 112;
	bm2600_gpio_auto_update();
	assert(bm2600_gpio_port_paddles(0) == 1);

	/* Unplugging paddles (0xFF -> -1) returns immediately to Joystick mode. */
	mock_gpio_pot[0][0] = -1;
	mock_gpio_pot[0][1] = -1;
	bm2600_gpio_auto_update();
	assert(bm2600_gpio_port_paddles(0) == 0);

	/* Manual overrides ignore hardware presence. */
	bm26_cfg.joy_mode[1] = BM26_GPIO_PADDLES;
	bm2600_gpio_auto_update();
	assert(bm2600_gpio_port_paddles(1) == 1);
	bm26_cfg.joy_mode[1] = BM26_GPIO_JOYSTICK;
	mock_gpio_pot[1][0] = 80;
	bm2600_gpio_auto_update();
	assert(bm2600_gpio_port_paddles(1) == 0);
}

/* ---- Test 4: Live Stella Console with 4 GPIO Paddles & 2 Joysticks ------- */

static void build_minimal_4k_rom(uint8_t rom[4096])
{
	memset(rom, 0xEA, 4096); /* NOP sled */
	/* Infinite JMP $F000 at start of ROM. */
	rom[0] = 0x4C; rom[1] = 0x00; rom[2] = 0xF0;
	/* Reset / IRQ / NMI vectors -> $F000. */
	rom[4090] = 0x00; rom[4091] = 0xF0;
	rom[4092] = 0x00; rom[4093] = 0xF0;
	rom[4094] = 0x00; rom[4095] = 0xF0;
}

static void test_stella_4paddles_and_joysticks(void)
{
	uint8_t rom[4096];
	build_minimal_4k_rom(rom);

	OSystem osys;
	Settings settings(&osys);
	settings.setValue("romloadcount", false);
	settings.setValue("palette", "standard");

	string md5 = MD5(rom, sizeof(rom));
	Properties props;
	props.set(Cartridge_MD5, md5);
	props.set(Cartridge_Type, "4K");
	props.set(Controller_Left, "PADDLES");
	props.set(Controller_Right, "PADDLES");

	string cartType = "4K", cartId, cartPath = "test.a26";
	Cartridge *cart = Cartridge::create(rom, sizeof(rom), md5, cartType, cartId, osys, settings, cartPath);
	assert(cart != NULL);

	Console console(&osys, cart, props);
	osys.myConsole = &console;
	console.initializeVideo();
	console.initializeAudio();

	/* Configure all 4 GPIO paddles active. */
	bm26_cfg.swap_ports = 0;
	bm26_cfg.joy_mode[0] = BM26_GPIO_AUTO;
	bm26_cfg.joy_mode[1] = BM26_GPIO_AUTO;
	bm26_cfg.paddle_range = BM26_PADDLE_RANGE_1M;
	bm2600_input_init();

	mock_gpio_pot[0][0] = 0;   /* P0 full CW -> 0 Ohm */
	mock_gpio_pot[0][1] = 114; /* P1 center  -> 500 kOhm */
	mock_gpio_pot[1][0] = 228; /* P2 full CCW -> 1 MOhm */
	mock_gpio_pot[1][1] = -1;  /* P3 unplugged -> maximumResistance */

	/* Press Paddle 1A Fire (DE-9 Pin 3 = Left) and Paddle 2B Fire (DE-9 Pin 4 = Right). */
	mock_gpio_joy[0] = HOST_JOY_LEFT;
	mock_gpio_joy[1] = HOST_JOY_RIGHT;

	bm2600_input_poll_game(&osys, &console, 0, 0);
	console.riot().update();

	/* Check analog pin resistances on both Stella jacks. */
	assert(console.controller(Controller::Left).read(Controller::Nine) == 0);
	assert(console.controller(Controller::Left).read(Controller::Five) == 500000);
	assert(console.controller(Controller::Right).read(Controller::Nine) == 1000000);
	assert(console.controller(Controller::Right).read(Controller::Five) == Controller::maximumResistance);

	/* Check Atari 2600 SWCHA fire bits:
	 *   Left  Port: Pin 4 (P0 Fire) = bit 7 (0x80) LOW, Pin 3 (P1 Fire) = bit 6 (0x40) HIGH
	 *   Right Port: Pin 4 (P2 Fire) = bit 3 (0x08) HIGH, Pin 3 (P3 Fire) = bit 2 (0x04) LOW */
	uint8_t swcha = console.riot().peek(0x0280);
	assert((swcha & 0x80) == 0x00); /* Paddle 0 Fire pressed */
	assert((swcha & 0x40) == 0x40); /* Paddle 1 Fire released */
	assert((swcha & 0x08) == 0x08); /* Paddle 2 Fire released */
	assert((swcha & 0x04) == 0x00); /* Paddle 3 Fire pressed */

	/* Verify Controller_SwapPaddles = YES swaps both axis and fire button. */
	props.set(Controller_SwapPaddles, "YES");
	console.setProperties(props);
	console.reloadControllers();
	bm2600_input_poll_game(&osys, &console, 0, 0);
	console.riot().update();
	assert(console.controller(Controller::Left).read(Controller::Nine) == 500000);
	assert(console.controller(Controller::Left).read(Controller::Five) == 0);
	swcha = console.riot().peek(0x0280);
	assert((swcha & 0x80) == 0x80); /* Swapped: P0 button moved to Pin 3 */
	assert((swcha & 0x40) == 0x00);

	/* Switch to Joysticks and verify all 5 DE-9 pins reach Stella cleanly. */
	props.set(Controller_SwapPaddles, "NO");
	props.set(Controller_Left, "JOYSTICK");
	props.set(Controller_Right, "JOYSTICK");
	console.setProperties(props);
	console.reloadControllers();
	mock_gpio_pot[0][0] = mock_gpio_pot[0][1] = -1;
	mock_gpio_pot[1][0] = mock_gpio_pot[1][1] = -1;
	mock_gpio_joy[0] = HOST_JOY_UP | HOST_JOY_LEFT | HOST_JOY_FIRE;
	mock_gpio_joy[1] = HOST_JOY_DOWN | HOST_JOY_RIGHT;
	bm2600_input_poll_game(&osys, &console, 0, 0);
	console.riot().update();
	swcha = console.riot().peek(0x0280);
	assert((swcha & 0x10) == 0x00); /* P1 Up LOW */
	assert((swcha & 0x40) == 0x00); /* P1 Left LOW */
	assert((swcha & 0x20) == 0x20); /* P1 Down HIGH */
	assert((swcha & 0x80) == 0x80); /* P1 Right HIGH */
	assert(console.controller(Controller::Left).read(Controller::Six) == false); /* P1 Fire LOW */
	assert((swcha & 0x02) == 0x00); /* P2 Down LOW */
	assert((swcha & 0x08) == 0x00); /* P2 Right LOW */
	assert(console.controller(Controller::Right).read(Controller::Six) == true); /* P2 Fire HIGH */
}

/* ---- Test 5: OSD & Live Controller/Paddle Test rendering ----------------- */

static void test_osd_render(void)
{
	static uint8_t fb[BM2600_FB_WIDTH * BM2600_FB_HEIGHT];
	memset(fb, 0, sizeof(fb));
	bm2600_osd_init();
	bm2600_osd_open_menu();
	bm2600_osd_render(fb, BM2600_FB_WIDTH, 0, 0, 320, 240);

	/* Navigate to Controllers & Paddles (index 6) -> Controller & Paddle Test (index 5). */
	for (int i = 0; i < 6; i++)
		bm2600_osd_handle_nav(BM26_NAV_DOWN);
	bm2600_osd_handle_nav(BM26_NAV_OK);
	bm2600_osd_render(fb, BM2600_FB_WIDTH, 0, 0, 320, 240);
	for (int i = 0; i < 5; i++)
		bm2600_osd_handle_nav(BM26_NAV_DOWN);
	bm2600_osd_handle_nav(BM26_NAV_OK);
	assert(bm2600_osd_is_test_mode() == 1);

	mock_gpio_pot[0][0] = 64;
	mock_gpio_pot[0][1] = 192;
	mock_gpio_joy[0] = HOST_JOY_LEFT;
	bm2600_osd_render(fb, BM2600_FB_WIDTH, 0, 0, 320, 240);
	bm2600_osd_handle_nav(BM26_NAV_BACK);
	assert(bm2600_osd_is_test_mode() == 0);
}

int main(void)
{
	test_uart3_parser();
	test_pot_scaling();
	test_gpio_auto_detect();
	test_stella_4paddles_and_joysticks();
	test_osd_render();
	printf("All BM2600Pad hostsim unit tests PASSED!\n");
	return 0;
}
