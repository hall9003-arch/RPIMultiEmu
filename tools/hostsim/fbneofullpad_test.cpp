/*
 * fbneofullpad_test.cpp - Host PC unit tests for FBNeoFullPad in RPIMultiEmu.
 *
 * Verifies:
 *   1. RP2040-Zero UART3 6-byte binary packet framing ([0xAA, 0x55, POT0..3]),
 *      0..228 clamping, 0xFF absent sentinel, and noise resync.
 *   2. POT (0..228) -> libretro analog [-32767..+32767] conversion across all
 *      sensitivity ranges and invert polarity.
 *   3. BM800Pad / BM2600Pad-identical GPIO Joystick/Paddle Auto-Detection state
 *      machine (attach, detach, joystick-only Up/Down/Fire override, wake delta).
 *   4. 4-Player GPIO Paddle input (J1 POT0/1 -> P1/P2, J2 POT2/3 -> P3/P4):
 *      - Zero jump on attach, smooth fractional relative MOUSE_X deltas
 *      - Absolute ANALOG_LEFT_X and POINTER_X values across all 4 ports
 *      - CX30 fire button mapping (Pin 3 Left -> Paddle A, Pin 4 Right -> Paddle B)
 *        without leaking Left/Right directions
 *      - Port swapping (swap_ports = 1)
 *      - USB mouse fallback on Port 0 when GPIO Paddle 0 is absent
 *   5. Full 4-player USB Gamepad support (buttons + L2/R2/L3/R3 + real dual
 *      analog sticks + Select+Start/L/R hotkeys) coexisting with GPIO joysticks.
 *   6. RGB565 OSD rendering & navigation including Controllers & Paddles,
 *      Live Controller & 4-Paddle Test, and Per-Game Save/Reset actions.
 *   7. Per-game config persistence under /fbneofullpad/configs/<romname>.cfg.
 */

#include "bmfbneo.h"
#include "gamecfg.h"
#include "input.h"
#include "osd.h"
#include "host.h"
#include "libretro.h"
#include "sdcard/sd_fs.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- Global bmfbf_cfg & platform stubs required by input.cpp / osd.cpp -- */

struct fbneofullpad_config bmfbf_cfg = {
	BMFBP_TATE_OFF,
	BMFBP_NEO_MVS,
	1,
	100,
	0,
	0,
	{ BMFBP_GPIO_AUTO, BMFBP_GPIO_AUTO },
	BMFBP_PADDLE_ROUTE_AUTO,
	BMFBP_PADDLE_RANGE_NORMAL,
	0,
	BMFBP_SCREEN_SCALE_DEF
};

static int mock_gpio_joy[2] = { 0, 0 };
static int mock_gpio_pot[2][2] = { { -1, -1 }, { -1, -1 } };
static int mock_paddles_online = 0;
static int mock_pad_state[HOST_PADS] = { -1, -1, -1, -1 };
static uint32_t mock_pad_buttons[HOST_PADS] = { 0, 0, 0, 0 };
static struct host_pad_input mock_pad_input[HOST_PADS];
static struct host_pad_info mock_pad_info[HOST_PADS];
static int mock_pad_info_valid[HOST_PADS] = { 0, 0, 0, 0 };
static int mock_mouse_dx = 0, mock_mouse_dy = 0;
static unsigned mock_mouse_btn = 0;
static double mock_time = 1.0;
static int mock_loaded = 1;
static int mock_game_cfg_active = 0;
static int mock_game_cfg_save_calls = 0;
static int mock_game_cfg_reset_calls = 0;
static int mock_global_cfg_save_calls = 0;
static int mock_apply_video_scale_calls = 0;
static double mock_last_view_scale = 1.0;

/* In-memory virtual SD filesystem for testing src/fbneofullpad/gamecfg.cpp */
struct MockSdEntry {
	int used;
	int is_dir;
	char path[128];
	char data[4096];
	int len;
};
static struct MockSdEntry mock_sd[32];

static void mock_sd_reset(void)
{
	memset(mock_sd, 0, sizeof(mock_sd));
}

static int mock_sd_find(const char *path)
{
	for (int i = 0; i < 32; i++) {
		if (mock_sd[i].used && strcmp(mock_sd[i].path, path) == 0)
			return i;
	}
	return -1;
}

extern "C" {
int fbneofullpad_load_rom(const char *path) { (void)path; return 1; }
void fbneofullpad_reset(void) {}
int fbneofullpad_save_state(int slot) { (void)slot; return 1; }
int fbneofullpad_load_state(int slot) { (void)slot; return 1; }
int fbneofullpad_is_loaded(void) { return mock_loaded; }
const char *fbneofullpad_get_rom_name(void) { return "warlords"; }
void fbneofullpad_get_status(char *buf, int len) { snprintf(buf, (size_t)len, "warlords (256x240 60.0Hz)"); }
const char *fbneofullpad_port_device_desc(int port) {
	return fbneofullpad_player_paddle_active(port) ? "Mouse (ball only)" : "Classic";
}
void fbneofullpad_apply_controller_modes(void) {
	fbneofullpad_gpio_auto_reset(0);
	fbneofullpad_gpio_auto_reset(1);
}
void fbneofullpad_apply_video_scale(void) {
	mock_apply_video_scale_calls++;
	mock_last_view_scale = (double)bmfbf_cfg.screen_scale / 100.0;
}
void fbneofullpad_show_toast(const char *msg) { (void)msg; }
void fbneofullpad_mark_options_dirty(void) {}
void fbneofullpad_set_osd_mode(int active) { (void)active; }
int fbneofullpad_config_save(void) { return 1; }
int fbneofullpad_config_save_global(void) { mock_global_cfg_save_calls++; return 1; }
int fbneofullpad_game_config_is_active(void) { return mock_loaded && mock_game_cfg_active; }
int fbneofullpad_game_config_save(void) {
	mock_game_cfg_save_calls++;
	mock_game_cfg_active = 1;
	return 1;
}
int fbneofullpad_game_config_reset(void) {
	mock_game_cfg_reset_calls++;
	mock_game_cfg_active = 0;
	return 1;
}

int sd_stat(const char *path, uint32_t *size, int *is_dir)
{
	int idx = mock_sd_find(path);
	if (idx < 0)
		return SD_NOT_FOUND;
	if (size) *size = (uint32_t)mock_sd[idx].len;
	if (is_dir) *is_dir = mock_sd[idx].is_dir;
	return SD_OK;
}

int sd_mkdir(const char *path)
{
	int idx = mock_sd_find(path);
	if (idx >= 0)
		return mock_sd[idx].is_dir ? SD_OK : SD_EXISTS;
	for (int i = 0; i < 32; i++) {
		if (!mock_sd[i].used) {
			mock_sd[i].used = 1;
			mock_sd[i].is_dir = 1;
			snprintf(mock_sd[i].path, sizeof(mock_sd[i].path), "%s", path);
			mock_sd[i].len = 0;
			return SD_OK;
		}
	}
	return SD_ERROR;
}

int sd_read_file(const char *path, char *buf, int size)
{
	if (size <= 0)
		return SD_INVALID;
	int idx = mock_sd_find(path);
	if (idx < 0 || mock_sd[idx].is_dir)
		return SD_NOT_FOUND;
	if (mock_sd[idx].len >= size)
		return SD_ERROR;
	memcpy(buf, mock_sd[idx].data, (size_t)mock_sd[idx].len);
	buf[mock_sd[idx].len] = '\0';
	return mock_sd[idx].len;
}

int sd_write_file(const char *path, const char *data, int len)
{
	if (len < 0 || len >= (int)sizeof(mock_sd[0].data))
		return SD_INVALID;
	int idx = mock_sd_find(path);
	if (idx < 0) {
		for (int i = 0; i < 32; i++) {
			if (!mock_sd[i].used) {
				idx = i;
				break;
			}
		}
	}
	if (idx < 0)
		return SD_ERROR;
	mock_sd[idx].used = 1;
	mock_sd[idx].is_dir = 0;
	snprintf(mock_sd[idx].path, sizeof(mock_sd[idx].path), "%s", path);
	memcpy(mock_sd[idx].data, data, (size_t)len);
	mock_sd[idx].data[len] = '\0';
	mock_sd[idx].len = len;
	return SD_OK;
}

int sd_unlink(const char *path)
{
	int idx = mock_sd_find(path);
	if (idx < 0)
		return SD_NOT_FOUND;
	mock_sd[idx].used = 0;
	return SD_OK;
}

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
void host_video_set_view_scaled(int x, int y, int w, int h, double a, double s) {
	(void)x; (void)y; (void)w; (void)h; (void)a;
	mock_last_view_scale = s;
}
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
int host_pad_info(int pad, struct host_pad_info *info) {
	if (pad < 0 || pad >= HOST_PADS || mock_pad_state[pad] < 0 || !mock_pad_info_valid[pad])
		return 0;
	*info = mock_pad_info[pad];
	return 1;
}
uint32_t host_pad_buttons(int pad) { return (pad >= 0 && pad < HOST_PADS) ? mock_pad_buttons[pad] : 0; }
int host_pad_input(int pad, struct host_pad_input *in) {
	if (pad < 0 || pad >= HOST_PADS || mock_pad_state[pad] < 0)
		return 0;
	*in = mock_pad_input[pad];
	return 1;
}
int host_gpio_joystick(int port) { return (port >= 0 && port < 2) ? mock_gpio_joy[port] : 0; }
int host_gpio_paddle(int port, int paddle) {
	return (port >= 0 && port < 2 && paddle >= 0 && paddle < 2) ? mock_gpio_pot[port][paddle] : -1;
}
int host_gpio_paddles_online(void) { return mock_paddles_online; }
unsigned host_mouse(int *dx, int *dy) {
	*dx = mock_mouse_dx;
	*dy = mock_mouse_dy;
	mock_mouse_dx = 0;
	mock_mouse_dy = 0;
	return mock_mouse_btn;
}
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
	uint8_t frame[4] = { 0, 0, 0, 0 };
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

	const uint8_t stream1[] = { 0x12, 0xAA, 0xAA, 0x55, 0, 114, 240, 0xFF };
	p.feed(stream1, sizeof(stream1));
	assert(p.read(0, 0) == 0);
	assert(p.read(0, 1) == 114);
	assert(p.read(1, 0) == 228);
	assert(p.read(1, 1) == -1);

	const uint8_t stream2[] = { 0xAA, 0x55, 0xFF, 0xFF, 0xFF, 0xFF };
	p.feed(stream2, sizeof(stream2));
	for (int port = 0; port < 2; port++)
		for (int pad = 0; pad < 2; pad++)
			assert(p.read(port, pad) == -1);
}

/* ---- Test 2: POT -> Analog scaling --------------------------------------- */

static void test_pot_to_analog(void)
{
	assert(fbneofullpad_pot_to_analog(-1,  BMFBP_PADDLE_RANGE_NORMAL, 0) == 0);
	assert(fbneofullpad_pot_to_analog(114, BMFBP_PADDLE_RANGE_NORMAL, 0) == 0);
	assert(fbneofullpad_pot_to_analog(0,   BMFBP_PADDLE_RANGE_NORMAL, 0) == 32767);
	assert(fbneofullpad_pot_to_analog(228, BMFBP_PADDLE_RANGE_NORMAL, 0) == -32767);
	assert(fbneofullpad_pot_to_analog(0,   BMFBP_PADDLE_RANGE_NORMAL, 1) == -32767);
	assert(fbneofullpad_pot_to_analog(228, BMFBP_PADDLE_RANGE_NORMAL, 1) == 32767);
	assert(fbneofullpad_pot_to_analog(250, BMFBP_PADDLE_RANGE_NORMAL, 0) == -32767);
	/* Both sensitivity modes reach full +/-32767 across 0..228, with Wide (1.35x)
	 * moving more per POT step than Normal (1.0x) so less knob turn is needed. */
	assert(fbneofullpad_pot_to_analog(0,   BMFBP_PADDLE_RANGE_WIDE, 0) == 32767);
	assert(fbneofullpad_pot_to_analog(228, BMFBP_PADDLE_RANGE_WIDE, 0) == -32767);
	int16_t norm_step = fbneofullpad_pot_to_analog(104, BMFBP_PADDLE_RANGE_NORMAL, 0);
	int16_t wide_step = fbneofullpad_pot_to_analog(104, BMFBP_PADDLE_RANGE_WIDE, 0);
	assert(norm_step == 3880);
	assert(wide_step == 5231);
	assert(wide_step > norm_step);
}

/* ---- Test 3: BM800Pad / BM2600Pad Auto-Detection state machine ----------- */

static void test_gpio_auto_detect(void)
{
	bmfbf_cfg.joy_mode[0] = BMFBP_GPIO_AUTO;
	bmfbf_cfg.joy_mode[1] = BMFBP_GPIO_AUTO;
	mock_gpio_joy[0] = mock_gpio_joy[1] = 0;
	mock_gpio_pot[0][0] = mock_gpio_pot[0][1] = -1;
	mock_gpio_pot[1][0] = mock_gpio_pot[1][1] = -1;
	fbneofullpad_input_init();

	/* Idle with no paddles -> Joystick */
	fbneofullpad_gpio_auto_update();
	assert(fbneofullpad_gpio_port_paddles(0) == 0);
	assert(fbneofullpad_gpio_port_paddles(1) == 0);

	/* Hot-plug paddles into Port 1 -> Port 1 switches to Paddles */
	mock_gpio_pot[0][0] = 100;
	mock_gpio_pot[0][1] = 150;
	fbneofullpad_gpio_auto_update();
	assert(fbneofullpad_gpio_port_paddles(0) == 1);
	assert(fbneofullpad_gpio_port_paddles(1) == 0);

	/* Pressing joystick-only Pin 1 (Up) overrides Port 1 back to Joystick */
	mock_gpio_joy[0] = HOST_JOY_UP;
	fbneofullpad_gpio_auto_update();
	assert(fbneofullpad_gpio_port_paddles(0) == 0);

	/* Release with tiny jitter (< 8) keeps Joystick override */
	mock_gpio_joy[0] = 0;
	mock_gpio_pot[0][0] = 104;
	fbneofullpad_gpio_auto_update();
	assert(fbneofullpad_gpio_port_paddles(0) == 0);

	/* Turning paddle knob >= 8 counts wakes Paddles back up */
	mock_gpio_pot[0][0] = 112;
	fbneofullpad_gpio_auto_update();
	assert(fbneofullpad_gpio_port_paddles(0) == 1);

	/* Unplugging returns immediately to Joystick */
	mock_gpio_pot[0][0] = -1;
	mock_gpio_pot[0][1] = -1;
	fbneofullpad_gpio_auto_update();
	assert(fbneofullpad_gpio_port_paddles(0) == 0);

	/* Manual overrides ignore hardware presence */
	bmfbf_cfg.joy_mode[1] = BMFBP_GPIO_PADDLES;
	fbneofullpad_gpio_auto_update();
	assert(fbneofullpad_gpio_port_paddles(1) == 1);
	bmfbf_cfg.joy_mode[1] = BMFBP_GPIO_JOYSTICK;
	mock_gpio_pot[1][0] = 80;
	fbneofullpad_gpio_auto_update();
	assert(fbneofullpad_gpio_port_paddles(1) == 0);
}

/* ---- Test 4: 4-Player Paddles (Analog + Mouse/Spinner + Pointer + Fire) -- */

static void test_4player_paddles(void)
{
	memset(mock_pad_state, -1, sizeof(mock_pad_state));
	bmfbf_cfg.joy_mode[0] = BMFBP_GPIO_AUTO;
	bmfbf_cfg.joy_mode[1] = BMFBP_GPIO_AUTO;
	bmfbf_cfg.paddle_range = BMFBP_PADDLE_RANGE_NORMAL;
	bmfbf_cfg.paddle_invert = 0;
	bmfbf_cfg.swap_ports = 0;
	fbneofullpad_input_init();

	/* Attach all 4 paddles */
	mock_gpio_pot[0][0] = 114; /* P1 center */
	mock_gpio_pot[0][1] = 0;   /* P2 full right */
	mock_gpio_pot[1][0] = 228; /* P3 full left */
	mock_gpio_pot[1][1] = 100; /* P4 slightly right */
	mock_gpio_joy[0] = HOST_JOY_LEFT;  /* P1 Fire (J1 Pin 3) */
	mock_gpio_joy[1] = HOST_JOY_RIGHT; /* P4 Fire (J2 Pin 4) */

	/* Frame 1 (attach): Analog-routed ports deliver exact absolute analog & pointer */
	for (int p = 0; p < 4; p++)
		fbneofullpad_input_set_port_paddle_mode(p, BMFBP_PORT_PADDLE_ANALOG);
	fbneofullpad_input_poll_frame(0);
	for (int p = 0; p < 4; p++) {
		assert(fbneofullpad_player_paddle_active(p) == 1);
		assert(fbneofullpad_input_state(p, RETRO_DEVICE_MOUSE, 0, RETRO_DEVICE_ID_MOUSE_X) == 0);
	}
	assert(fbneofullpad_input_state(0, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_LEFT, RETRO_DEVICE_ID_ANALOG_X) == 0);
	assert(fbneofullpad_input_state(1, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_LEFT, RETRO_DEVICE_ID_ANALOG_X) == 32767);
	assert(fbneofullpad_input_state(2, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_LEFT, RETRO_DEVICE_ID_ANALOG_X) == -32767);
	assert(fbneofullpad_input_state(3, RETRO_DEVICE_POINTER, 0, RETRO_DEVICE_ID_POINTER_X) > 0);
	assert(fbneofullpad_input_state(3, RETRO_DEVICE_POINTER, 0, RETRO_DEVICE_ID_POINTER_PRESSED) == 1);

	/* Switch to Mouse/Spinner routing (e.g. Warlords "Mouse (ball only)"):
	 * Verify CX30 fire buttons map to JOYPAD_B & MOUSE_LEFT without leaking Left/Right,
	 * and RETRO_DEVICE_ANALOG is NOT polluted by the off-center paddle knobs! */
	for (int p = 0; p < 4; p++)
		fbneofullpad_input_set_port_paddle_mode(p, BMFBP_PORT_PADDLE_MOUSE);
	assert(fbneofullpad_input_state(0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_B) == 1);
	assert(fbneofullpad_input_state(0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_LEFT) == 0);
	assert(fbneofullpad_input_state(0, RETRO_DEVICE_MOUSE,  0, RETRO_DEVICE_ID_MOUSE_LEFT) == 1);
	assert(fbneofullpad_input_state(1, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_B) == 0);
	assert(fbneofullpad_input_state(2, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_B) == 0);
	assert(fbneofullpad_input_state(3, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_B) == 1);
	assert(fbneofullpad_input_state(1, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_LEFT, RETRO_DEVICE_ID_ANALOG_X) == 0);
	assert(fbneofullpad_input_state(2, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_LEFT, RETRO_DEVICE_ID_ANALOG_X) == 0);
	assert(fbneofullpad_input_state(3, RETRO_DEVICE_POINTER, 0, RETRO_DEVICE_ID_POINTER_X) == 0);

	/* Frame 2 (Mouse mode, Normal 1.0x = 3.75 counts/step):
	 * P1 CW (-10 POT -> +37 dx, rem 50), P3 CW (-4 POT -> +15 dx), P4 CCW (+4 POT -> -15 dx) */
	mock_gpio_pot[0][0] = 104;
	mock_gpio_pot[1][0] = 224; /* CW by 4 -> +15 dx */
	mock_gpio_pot[1][1] = 104; /* CCW by 4 -> -15 dx */
	fbneofullpad_input_poll_frame(0);
	assert(fbneofullpad_input_state(0, RETRO_DEVICE_MOUSE, 0, RETRO_DEVICE_ID_MOUSE_X) == 37);
	assert(fbneofullpad_input_state(1, RETRO_DEVICE_MOUSE, 0, RETRO_DEVICE_ID_MOUSE_X) == 0);
	assert(fbneofullpad_input_state(2, RETRO_DEVICE_MOUSE, 0, RETRO_DEVICE_ID_MOUSE_X) == 15);
	assert(fbneofullpad_input_state(3, RETRO_DEVICE_MOUSE, 0, RETRO_DEVICE_ID_MOUSE_X) == -15);

	/* Full 0..228 rotation is reflected in-game for both Normal (1.0x) and Wide (1.35x),
	 * with Wide emitting ~1.35x more movement per POT step (less knob rotation needed). */
	fbneofullpad_input_flush();
	mock_gpio_pot[0][0] = 228;
	fbneofullpad_input_poll_frame(0);
	assert(fbneofullpad_input_state(0, RETRO_DEVICE_MOUSE, 0, RETRO_DEVICE_ID_MOUSE_X) == 0);
	int norm_sweep = 0;
	for (int pot = 227; pot >= 0; pot--) {
		mock_gpio_pot[0][0] = pot;
		fbneofullpad_input_poll_frame(0);
		int16_t dx = fbneofullpad_input_state(0, RETRO_DEVICE_MOUSE, 0, RETRO_DEVICE_ID_MOUSE_X);
		assert(dx >= 3 && dx <= 4);
		norm_sweep += dx;
	}
	assert(norm_sweep == 855);

	bmfbf_cfg.paddle_range = BMFBP_PADDLE_RANGE_WIDE;
	fbneofullpad_input_flush();
	mock_gpio_pot[0][0] = 228;
	fbneofullpad_input_poll_frame(0);
	assert(fbneofullpad_input_state(0, RETRO_DEVICE_MOUSE, 0, RETRO_DEVICE_ID_MOUSE_X) == 0);
	int wide_sweep = 0;
	for (int pot = 227; pot >= 0; pot--) {
		mock_gpio_pot[0][0] = pot;
		fbneofullpad_input_poll_frame(0);
		int16_t dx = fbneofullpad_input_state(0, RETRO_DEVICE_MOUSE, 0, RETRO_DEVICE_ID_MOUSE_X);
		assert(dx >= 5 && dx <= 6);
		wide_sweep += dx;
	}
	assert(wide_sweep == 1153);
	assert(wide_sweep > norm_sweep);
	bmfbf_cfg.paddle_range = BMFBP_PADDLE_RANGE_NORMAL;

	/* Regression: switching from Warlords (Mouse) to a standard digital joystick game
	 * (BMFBP_PORT_PADDLE_NONE) while paddles are still plugged in and turned full CCW
	 * (POT0 = 228 -> -32767) must NOT pull RETRO_DEVICE_ANALOG Left or block USB pads! */
	for (int p = 0; p < 4; p++)
		fbneofullpad_input_set_port_paddle_mode(p, BMFBP_PORT_PADDLE_NONE);
	mock_gpio_pot[0][0] = 228; /* Full CCW (would be -32767 left if leaked) */
	mock_gpio_joy[0] = 0;
	mock_pad_state[0] = 0;
	memset(&mock_pad_input[0], 0, sizeof(mock_pad_input[0]));
	mock_pad_info_valid[0] = 0;
	fbneofullpad_input_poll_frame(0);
	assert(fbneofullpad_player_paddle_active(0) == 1);
	assert(fbneofullpad_input_state(0, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_LEFT, RETRO_DEVICE_ID_ANALOG_X) == 0);
	assert(fbneofullpad_input_state(0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_LEFT) == 0);
	mock_pad_state[0] = HOST_PAD_RIGHT;
	fbneofullpad_input_poll_frame(0);
	assert(fbneofullpad_input_state(0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_RIGHT) == 1);
	assert(fbneofullpad_input_state(0, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_LEFT, RETRO_DEVICE_ID_ANALOG_X) == 32767);
	mock_pad_state[0] = -1;

	/* Verify swap_ports swaps J1 <-> J2 cleanly (J2 becomes P1/P2, J1 becomes P3/P4) */
	for (int p = 0; p < 4; p++)
		fbneofullpad_input_set_port_paddle_mode(p, BMFBP_PORT_PADDLE_ANALOG);
	bmfbf_cfg.swap_ports = 1;
	fbneofullpad_input_flush();
	mock_gpio_pot[0][0] = 0;   /* J1 A -> now P3 (+32767) */
	mock_gpio_pot[1][0] = 228; /* J2 A -> now P1 (-32767) */
	fbneofullpad_input_poll_frame(0);
	assert(fbneofullpad_input_state(0, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_LEFT, RETRO_DEVICE_ID_ANALOG_X) == -32767);
	assert(fbneofullpad_input_state(2, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_LEFT, RETRO_DEVICE_ID_ANALOG_X) == 32767);

	/* Verify USB mouse fallback on Port 0 when GPIO paddles are unplugged */
	for (int p = 0; p < 4; p++)
		fbneofullpad_input_set_port_paddle_mode(p, BMFBP_PORT_PADDLE_MOUSE);
	bmfbf_cfg.swap_ports = 0;
	mock_gpio_pot[0][0] = mock_gpio_pot[0][1] = -1;
	mock_gpio_pot[1][0] = mock_gpio_pot[1][1] = -1;
	mock_gpio_joy[0] = mock_gpio_joy[1] = 0;
	mock_mouse_dx = 17;
	mock_mouse_dy = -9;
	mock_mouse_btn = HOST_MOUSE_RIGHT;
	fbneofullpad_input_poll_frame(0);
	assert(fbneofullpad_player_paddle_active(0) == 0);
	assert(fbneofullpad_input_state(0, RETRO_DEVICE_MOUSE, 0, RETRO_DEVICE_ID_MOUSE_X) == 17);
	assert(fbneofullpad_input_state(0, RETRO_DEVICE_MOUSE, 0, RETRO_DEVICE_ID_MOUSE_Y) == -9);
	assert(fbneofullpad_input_state(0, RETRO_DEVICE_MOUSE, 0, RETRO_DEVICE_ID_MOUSE_RIGHT) == 1);
}

/* ---- Test 5: Full 4-Player USB Gamepads + GPIO Joysticks ----------------- */

static void test_usb_gamepads_and_joysticks(void)
{
	bmfbf_cfg.joy_mode[0] = BMFBP_GPIO_AUTO;
	bmfbf_cfg.joy_mode[1] = BMFBP_GPIO_AUTO;
	bmfbf_cfg.swap_ports = 0;
	mock_gpio_pot[0][0] = mock_gpio_pot[0][1] = -1;
	mock_gpio_pot[1][0] = mock_gpio_pot[1][1] = -1;
	memset(mock_pad_input, 0, sizeof(mock_pad_input));
	fbneofullpad_input_init();

	/* Connect 4 USB gamepads: P1..P4 */
	for (int i = 0; i < HOST_PADS; i++) {
		mock_pad_state[i] = 0;
		mock_pad_buttons[i] = 0;
	}
	mock_pad_state[0] = HOST_PAD_UP | HOST_PAD_A | HOST_PAD_START;
	mock_pad_buttons[0] = (1u << 8) | (1u << 11); /* L2 + R3 */
	mock_pad_input[0].axis_mask = 0x0Fu;
	mock_pad_input[0].axes[0] = { 255, 0, 255 }; /* Left Stick X -> +32767 */
	mock_pad_input[0].axes[1] = { 128, 0, 255 }; /* Left Stick Y -> deadzone 0 */
	mock_pad_input[0].axes[2] = {   0, 0, 255 }; /* Right Stick X -> -32767 */
	mock_pad_input[0].axes[3] = { 128, 0, 255 };

	mock_pad_state[3] = HOST_PAD_X | HOST_PAD_SELECT; /* Player 4 button + coin */

	/* GPIO Joystick on J2 (Player 2) with Fire 1 & optional Fire 2 */
	mock_gpio_joy[0] = 0;
	mock_gpio_joy[1] = HOST_JOY_DOWN | HOST_JOY_RIGHT | HOST_JOY_FIRE | HOST_JOY_FIRE2;

	fbneofullpad_input_poll_frame(0);

	assert(fbneofullpad_input_state(0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_UP) == 1);
	assert(fbneofullpad_input_state(0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_B) == 1);
	assert(fbneofullpad_input_state(0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_START) == 1);
	assert(fbneofullpad_input_state(0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_L2) == 1);
	assert(fbneofullpad_input_state(0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_R3) == 1);
	assert(fbneofullpad_input_state(0, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_LEFT, RETRO_DEVICE_ID_ANALOG_X) > 32000);
	assert(fbneofullpad_input_state(0, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_RIGHT, RETRO_DEVICE_ID_ANALOG_X) < -32000);

	assert(fbneofullpad_input_state(1, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_DOWN) == 1);
	assert(fbneofullpad_input_state(1, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_RIGHT) == 1);
	assert(fbneofullpad_input_state(1, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_B) == 1);
	assert(fbneofullpad_input_state(1, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_A) == 1);

	assert(fbneofullpad_input_state(3, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_Y) == 1);
	assert(fbneofullpad_input_state(3, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_SELECT) == 1);

	/* Select+Start triggers OSD toggle and suppresses Start/Select from game */
	mock_pad_state[0] = HOST_PAD_SELECT | HOST_PAD_START;
	fbneofullpad_input_poll_frame(0);
	assert(fbneofullpad_input_take_osd_toggle() == 1);
	assert(fbneofullpad_input_state(0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_START) == 0);
	assert(fbneofullpad_input_state(0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_SELECT) == 0);

	/* Generic USB gamepad with custom axis mapping (8BitDo M30 2.4G: axes 3/4):
	 * resting axis 0 at minimum (0) must NOT pull Left Stick X to -32767! */
	mock_pad_state[0] = 0;
	memset(&mock_pad_input[0], 0, sizeof(mock_pad_input[0]));
	memset(&mock_pad_info[0], 0, sizeof(mock_pad_info[0]));
	snprintf(mock_pad_info[0].usb_id, sizeof(mock_pad_info[0].usb_id), "venca3-24");
	mock_pad_info[0].known = 0;
	mock_pad_info_valid[0] = 1;
	mock_pad_input[0].axis_mask = 0x1Fu;
	mock_pad_input[0].axes[0] = {   0, 0, 255 }; /* Non-stick axis sitting at min */
	mock_pad_input[0].axes[1] = {   0, 0, 255 };
	mock_pad_input[0].axes[2] = {   0, 0, 255 };
	mock_pad_input[0].axes[3] = { 128, 0, 255 }; /* M30 X centered */
	mock_pad_input[0].axes[4] = { 128, 0, 255 }; /* M30 Y centered */
	fbneofullpad_input_poll_frame(0);
	assert(fbneofullpad_input_state(0, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_LEFT, RETRO_DEVICE_ID_ANALOG_X) == 0);
	assert(fbneofullpad_input_state(0, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_LEFT, RETRO_DEVICE_ID_ANALOG_Y) == 0);
	assert(fbneofullpad_input_state(0, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_RIGHT, RETRO_DEVICE_ID_ANALOG_X) == 0);
	mock_pad_input[0].axes[3] = { 255, 0, 255 }; /* M30 X right */
	fbneofullpad_input_poll_frame(0);
	assert(fbneofullpad_input_state(0, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_LEFT, RETRO_DEVICE_ID_ANALOG_X) > 32000);
	mock_pad_info_valid[0] = 0;
}

/* ---- Test 6: OSD Controllers & Live 4-Paddle Test rendering -------------- */

static void test_osd_render(void)
{
	static uint16_t fb[FBNEOFULLPAD_OSD_W * FBNEOFULLPAD_OSD_H];
	memset(fb, 0, sizeof(fb));
	mock_loaded = 1;
	mock_paddles_online = 1;
	fbneofullpad_osd_init();
	fbneofullpad_osd_open();
	fbneofullpad_osd_render(fb, FBNEOFULLPAD_OSD_W);

	/* Main menu (loaded): item 6 = Controllers & Paddles */
	for (int i = 0; i < 6; i++)
		fbneofullpad_osd_handle_nav(BMFBP_NAV_DOWN);
	fbneofullpad_osd_handle_nav(BMFBP_NAV_ACCEPT);
	fbneofullpad_osd_render(fb, FBNEOFULLPAD_OSD_W);

	/* Cycle Port 1 GPIO Mode: Auto -> Joystick -> Paddles -> Auto */
	assert(bmfbf_cfg.joy_mode[0] == BMFBP_GPIO_AUTO);
	fbneofullpad_osd_handle_nav(BMFBP_NAV_RIGHT);
	assert(bmfbf_cfg.joy_mode[0] == BMFBP_GPIO_JOYSTICK);
	fbneofullpad_osd_handle_nav(BMFBP_NAV_RIGHT);
	assert(bmfbf_cfg.joy_mode[0] == BMFBP_GPIO_PADDLES);
	fbneofullpad_osd_handle_nav(BMFBP_NAV_RIGHT);
	assert(bmfbf_cfg.joy_mode[0] == BMFBP_GPIO_AUTO);

	/* Navigate to item 3: Paddle Sensitivity toggles only between Normal (1.0x) and Wide (1.35x) */
	bmfbf_cfg.paddle_range = BMFBP_PADDLE_RANGE_NORMAL;
	for (int i = 0; i < 3; i++)
		fbneofullpad_osd_handle_nav(BMFBP_NAV_DOWN);
	fbneofullpad_osd_handle_nav(BMFBP_NAV_RIGHT);
	assert(bmfbf_cfg.paddle_range == BMFBP_PADDLE_RANGE_WIDE);
	fbneofullpad_osd_handle_nav(BMFBP_NAV_RIGHT);
	assert(bmfbf_cfg.paddle_range == BMFBP_PADDLE_RANGE_NORMAL);
	fbneofullpad_osd_handle_nav(BMFBP_NAV_LEFT);
	assert(bmfbf_cfg.paddle_range == BMFBP_PADDLE_RANGE_WIDE);
	fbneofullpad_osd_handle_nav(BMFBP_NAV_LEFT);
	assert(bmfbf_cfg.paddle_range == BMFBP_PADDLE_RANGE_NORMAL);

	/* Navigate to item 7: Controller & Paddle Test */
	for (int i = 0; i < 4; i++)
		fbneofullpad_osd_handle_nav(BMFBP_NAV_DOWN);
	fbneofullpad_osd_handle_nav(BMFBP_NAV_ACCEPT);
	assert(fbneofullpad_osd_is_test_mode() == 1);

	mock_gpio_pot[0][0] = 64;
	mock_gpio_pot[0][1] = 192;
	mock_gpio_pot[1][0] = 10;
	mock_gpio_pot[1][1] = 220;
	mock_gpio_joy[0] = HOST_JOY_LEFT;
	fbneofullpad_osd_render(fb, FBNEOFULLPAD_OSD_W);

	/* Back exits test mode to Controllers, then back to Main Menu */
	fbneofullpad_osd_handle_nav(BMFBP_NAV_BACK);
	assert(fbneofullpad_osd_is_test_mode() == 0);
	fbneofullpad_osd_handle_nav(BMFBP_NAV_BACK);

	/* Main menu (loaded): item 8 = Video & CRT -> row 0 = Screen Scale (live) */
	bmfbf_cfg.screen_scale = BMFBP_SCREEN_SCALE_DEF;
	mock_apply_video_scale_calls = 0;
	for (int i = 0; i < 8; i++)
		fbneofullpad_osd_handle_nav(BMFBP_NAV_DOWN);
	fbneofullpad_osd_handle_nav(BMFBP_NAV_ACCEPT);
	fbneofullpad_osd_render(fb, FBNEOFULLPAD_OSD_W);
	fbneofullpad_osd_handle_nav(BMFBP_NAV_LEFT);
	fbneofullpad_osd_handle_nav(BMFBP_NAV_LEFT);
	assert(bmfbf_cfg.screen_scale == 98);
	assert(mock_apply_video_scale_calls == 2);
	assert(mock_last_view_scale > 0.979 && mock_last_view_scale < 0.981);
	fbneofullpad_osd_render(fb, FBNEOFULLPAD_OSD_W);
	fbneofullpad_osd_handle_nav(BMFBP_NAV_RIGHT);
	assert(bmfbf_cfg.screen_scale == 99);
	assert(mock_last_view_scale > 0.989 && mock_last_view_scale < 0.991);
	fbneofullpad_osd_handle_nav(BMFBP_NAV_ACCEPT);
	assert(bmfbf_cfg.screen_scale == 100);
	assert(mock_apply_video_scale_calls == 4);
	assert(mock_last_view_scale > 0.999 && mock_last_view_scale < 1.001);
	fbneofullpad_osd_handle_nav(BMFBP_NAV_BACK);

	/* Main menu (loaded): items 10=Save Game, 11=Reset Game, 12=Save Global */
	mock_game_cfg_active = 0;
	mock_game_cfg_save_calls = 0;
	mock_game_cfg_reset_calls = 0;
	mock_global_cfg_save_calls = 0;
	for (int i = 0; i < 10; i++)
		fbneofullpad_osd_handle_nav(BMFBP_NAV_DOWN);
	fbneofullpad_osd_handle_nav(BMFBP_NAV_ACCEPT);
	assert(mock_game_cfg_save_calls == 1);
	assert(mock_game_cfg_active == 1);
	fbneofullpad_osd_render(fb, FBNEOFULLPAD_OSD_W);

	fbneofullpad_osd_handle_nav(BMFBP_NAV_DOWN);
	fbneofullpad_osd_handle_nav(BMFBP_NAV_ACCEPT);
	assert(mock_game_cfg_reset_calls == 1);
	assert(mock_game_cfg_active == 0);

	fbneofullpad_osd_handle_nav(BMFBP_NAV_DOWN);
	fbneofullpad_osd_handle_nav(BMFBP_NAV_ACCEPT);
	assert(mock_global_cfg_save_calls == 1);
}

/* ---- Test 7: Per-game settings (/fbneofullpad/configs/<romname>.cfg) ----- */

static void test_per_game_configs(void)
{
	mock_sd_reset();

	struct fbneofullpad_config global_cfg = {
		BMFBP_TATE_OFF,
		BMFBP_NEO_MVS,
		1,
		100,
		0,
		2,
		{ BMFBP_GPIO_AUTO, BMFBP_GPIO_AUTO },
		BMFBP_PADDLE_ROUTE_AUTO,
		BMFBP_PADDLE_RANGE_NORMAL,
		0,
		BMFBP_SCREEN_SCALE_DEF
	};

	/* Screen scale parser accepts percent ints, legacy 0.xx floats, and clamps */
	assert(fbneofullpad_parse_screen_scale(NULL) == 100);
	assert(fbneofullpad_parse_screen_scale("") == 100);
	assert(fbneofullpad_parse_screen_scale("abc") == 100);
	assert(fbneofullpad_parse_screen_scale("94") == 94);
	assert(fbneofullpad_parse_screen_scale("0.94") == 94);
	assert(fbneofullpad_parse_screen_scale("1.0") == 100);
	assert(fbneofullpad_parse_screen_scale("50") == BMFBP_SCREEN_SCALE_MIN);
	assert(fbneofullpad_parse_screen_scale("0.50") == BMFBP_SCREEN_SCALE_MIN);
	assert(fbneofullpad_parse_screen_scale("120") == BMFBP_SCREEN_SCALE_MAX);

	/* First-time /fbneofullpad/configs init creates dir and seeds warlords.cfg (wide) */
	fbneofullpad_gamecfg_init_dir();
	assert(fbneofullpad_gamecfg_exists("warlords") == 1);
	assert(fbneofullpad_gamecfg_exists("arkanoid") == 0);

	/* Loading warlords applies only paddle_range=wide and inherits everything else */
	struct fbneofullpad_config active_cfg;
	unsigned ovr_mask = 0;
	assert(fbneofullpad_gamecfg_load("warlords", &global_cfg, &active_cfg, &ovr_mask) == 1);
	assert(active_cfg.paddle_range == BMFBP_PADDLE_RANGE_WIDE);
	assert(ovr_mask == BMFBP_OVR_PADDLE_RANGE);
	assert(active_cfg.analog_speed == 100);
	assert(active_cfg.paddle_invert == 0);
	assert(active_cfg.joy_mode[0] == BMFBP_GPIO_AUTO);
	assert(active_cfg.screen_scale == 100);

	/* Game without a config file inherits exact global defaults */
	assert(fbneofullpad_gamecfg_load("arkanoid", &global_cfg, &active_cfg, &ovr_mask) == 0);
	assert(active_cfg.paddle_range == BMFBP_PADDLE_RANGE_NORMAL);
	assert(active_cfg.screen_scale == 100);
	assert(ovr_mask == 0);

	/* Save a full custom per-game config for tempest and verify round-trip */
	struct fbneofullpad_config custom = global_cfg;
	custom.tate_mode = BMFBP_TATE_CW;
	custom.neogeo_mode = BMFBP_NEO_UNIBIOS;
	custom.diag_input = 0;
	custom.analog_speed = 150;
	custom.swap_ports = 1;
	custom.joy_mode[0] = BMFBP_GPIO_PADDLES;
	custom.joy_mode[1] = BMFBP_GPIO_JOYSTICK;
	custom.paddle_route = BMFBP_PADDLE_ROUTE_ANALOG;
	custom.paddle_range = BMFBP_PADDLE_RANGE_WIDE;
	custom.paddle_invert = 1;
	custom.screen_scale = 92;
	assert(fbneofullpad_gamecfg_save("tempest", &custom) == 1);
	assert(fbneofullpad_gamecfg_exists("tempest") == 1);

	assert(fbneofullpad_gamecfg_load("tempest", &global_cfg, &active_cfg, &ovr_mask) == 1);
	assert(active_cfg.tate_mode == BMFBP_TATE_CW);
	assert(active_cfg.neogeo_mode == BMFBP_NEO_UNIBIOS);
	assert(active_cfg.diag_input == 0);
	assert(active_cfg.analog_speed == 150);
	assert(active_cfg.swap_ports == 1);
	assert(active_cfg.joy_mode[0] == BMFBP_GPIO_PADDLES);
	assert(active_cfg.joy_mode[1] == BMFBP_GPIO_JOYSTICK);
	assert(active_cfg.paddle_route == BMFBP_PADDLE_ROUTE_ANALOG);
	assert(active_cfg.paddle_range == BMFBP_PADDLE_RANGE_WIDE);
	assert(active_cfg.paddle_invert == 1);
	assert(active_cfg.screen_scale == 92);
	assert(ovr_mask == 0x7FFu);

	/* Legacy removed paddle_range=tight safely falls back to Normal (1.0x) */
	assert(fbneofullpad_parse_paddle_range("tight") == BMFBP_PADDLE_RANGE_NORMAL);
	assert(fbneofullpad_parse_paddle_range("fine") == BMFBP_PADDLE_RANGE_NORMAL);

	/* Partial per-game file using float scale alias overrides only screen_scale */
	static const char scale_only[] = "scale=0.93\r\n";
	assert(sd_write_file("/fbneofullpad/configs/centiped.cfg",
	                     scale_only, (int)(sizeof(scale_only) - 1)) == SD_OK);
	assert(fbneofullpad_gamecfg_load("centiped", &global_cfg, &active_cfg, &ovr_mask) == 1);
	assert(active_cfg.screen_scale == 93);
	assert(ovr_mask == BMFBP_OVR_SCREEN_SCALE);
	assert(active_cfg.paddle_range == BMFBP_PADDLE_RANGE_NORMAL);

	/* Deleting warlords.cfg restores defaults and init_dir does NOT re-seed it */
	assert(fbneofullpad_gamecfg_delete("warlords") == 1);
	assert(fbneofullpad_gamecfg_exists("warlords") == 0);
	fbneofullpad_gamecfg_init_dir();
	assert(fbneofullpad_gamecfg_exists("warlords") == 0);
	assert(fbneofullpad_gamecfg_load("warlords", &global_cfg, &active_cfg, &ovr_mask) == 0);
	assert(active_cfg.paddle_range == BMFBP_PADDLE_RANGE_NORMAL);

	/* Path sanitization rejects empty/dot names and strips directories */
	char path[128];
	assert(fbneofullpad_gamecfg_path("", path, sizeof(path)) == 0);
	assert(fbneofullpad_gamecfg_path("..", path, sizeof(path)) == 0);
	assert(fbneofullpad_gamecfg_path("/fbneofullpad/roms/warlords", path, sizeof(path)) == 1);
	assert(strcmp(path, "/fbneofullpad/configs/warlords.cfg") == 0);
}

int main(void)
{
	test_uart3_parser();
	test_pot_to_analog();
	test_gpio_auto_detect();
	test_4player_paddles();
	test_usb_gamepads_and_joysticks();
	test_osd_render();
	test_per_game_configs();
	printf("All FBNeoFullPad hostsim unit tests PASSED!\n");
	return 0;
}
