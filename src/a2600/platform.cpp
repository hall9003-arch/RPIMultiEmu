/*
 * platform.cpp - BM2600Pad Atari 2600 platform layer and main loop.
 *
 * BM2600Pad - Bare-metal Atari 2600 emulator with GPIO joysticks & 4 paddles
 * for Raspberry Pi 4 & 5 in RPIMultiEmu.
 * Copyright (C) 2026 hall9003-arch <https://github.com/hall9003-arch/RPIMultiEmu>
 * Powered by Stella (Copyright (C) 1995-2014 Bradford W. Mott, Stephen Anthony,
 * and the Stella Team; GPL-2.0-or-later).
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

#include "bm2600.h"
#include "input.h"
#include "osd.h"
#include "../host.h"
#include "../av/audio_sync.h"

#include "Cart.hxx"
#include "Console.hxx"
#include "M6532.hxx"
#include "MD5.hxx"
#include "OSystem.hxx"
#include "Paddles.hxx"
#include "Props.hxx"
#include "PropsSet.hxx"
#include "Serializer.hxx"
#include "Settings.hxx"
#include "Sound.hxx"
#include "StateManager.hxx"
#include "Switches.hxx"
#include "System.hxx"
#include "TIA.hxx"
#include "Stubs.hxx"

extern "C" {
#define MINIZ_NO_STDIO
#define MINIZ_NO_TIME
#define MINIZ_NO_ZLIB_COMPATIBLE_NAMES
#include "miniz.h"
}

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

struct bm2600_config bm26_cfg = {
	BM2600_PAL_STANDARD,                    /* palette */
	1,                                      /* tv_color (Color) */
	1,                                      /* left_diff_b (B/Novice) */
	1,                                      /* right_diff_b (B/Novice) */
	0,                                      /* swap_ports */
	0,                                      /* state_slot */
	{BM26_GPIO_AUTO, BM26_GPIO_AUTO},       /* joy_mode[0..1] */
	BM26_PADDLE_RANGE_1M                    /* paddle_range (1.0 MOhm) */
};

/* ---- Stella core & framebuffer state ------------------------------------ */

static OSystem      st_osystem;
static StateManager st_state_mgr(&st_osystem);
static Console     *st_console   = NULL;
static Cartridge   *st_cartridge = NULL;
static Settings    *st_settings  = NULL;
static Properties   st_base_props;
static int          st_has_base_props = 0;

static uint8_t *fb_pixels = NULL;
static int fb_pitch = 0;
static int game_w = 160, game_h = 210;
static int last_view_w = 0, last_view_h = 0;
static int osd_view_active = 0;
static const uint32_t *cached_pal = NULL;

static double target_fps = 59.92;
static double refresh_rate = 60.0;
static int refresh_measured = 0;
static int vsync_lock = 0;
static int refresh_refined = 0;
static double vbl_window_start = 0.0;
static double vbl_last = 0.0;
static long vbl_count = 0;

/* ---- Audio state (TIA 31400 Hz -> 48000 Hz DRC resampler) --------------- */

#define STELLA_AUDIO_RATE    31400u
#define AUDIO_MAX_OUT_FRAMES 2048
#define DC_BLOCK_R           65274 /* 0.996 * 65536 (~20 Hz cutoff at 31.4 kHz) */

static unsigned sound_hw_rate = 0;
static int16_t tia_audio_buf[1024 * 2];
static int16_t audio_out_stereo[AUDIO_MAX_OUT_FRAMES * 2];
static const int16_t audio_silence[1024 * 2] = {0};
static struct audio_sync_state audio_sync;

static int32_t dc_x_l = 0, dc_y_l = 0;
static int32_t dc_x_r = 0, dc_y_r = 0;

/* ---- Cartridge, toast & switch pulse state ------------------------------ */

static int cart_loaded = 0;
static char cart_display_name[64] = "(None)";
static char cart_info_str[64] = "";
static char cart_state_base[64] = "cart";

static char toast_msg[64] = "";
static double toast_until = 0.0;

static int pulse_reset_frames  = 0;
static int pulse_select_frames = 0;

/* Pi 5 physical power button hook (called from core 0 via src/pi45/board.cpp) */
static volatile int request_power = -1;

extern "C" void bma_request_power(int power_off)
{
	request_power = power_off ? 1 : 0;
}

static void handle_power_request(void)
{
	if (request_power >= 0) {
		int power_off = request_power;
		request_power = -1;
		bm2600_save_config();
		if (power_off)
			host_power_off();
		else
			host_reboot();
	}
}

/* ---- Helpers ------------------------------------------------------------ */

static int opt_bool(const char *name, int def)
{
	const char *v = host_option(name, def ? "1" : "0");
	return strcmp(v, "1") == 0 || strcmp(v, "on") == 0 ||
	       strcmp(v, "true") == 0 || strcmp(v, "yes") == 0;
}

static int parse_joy_mode(const char *v)
{
	if (!v)
		return BM26_GPIO_AUTO;
	if (strcasecmp(v, "paddles") == 0)
		return BM26_GPIO_PADDLES;
	if (strcasecmp(v, "joystick") == 0)
		return BM26_GPIO_JOYSTICK;
	return BM26_GPIO_AUTO;
}

static const char *joy_mode_str(int mode)
{
	if (mode == BM26_GPIO_PADDLES)  return "paddles";
	if (mode == BM26_GPIO_JOYSTICK) return "joystick";
	return "auto";
}

static int parse_paddle_range(const char *v)
{
	if (!v)
		return BM26_PADDLE_RANGE_1M;
	if (strcasecmp(v, "wide") == 0 || strcasecmp(v, "1.4m") == 0)
		return BM26_PADDLE_RANGE_1M4;
	if (strcasecmp(v, "tight") == 0 || strcasecmp(v, "850k") == 0)
		return BM26_PADDLE_RANGE_850K;
	return BM26_PADDLE_RANGE_1M;
}

static const char *paddle_range_str(int r)
{
	if (r == BM26_PADDLE_RANGE_1M4)  return "wide";
	if (r == BM26_PADDLE_RANGE_850K) return "tight";
	return "authentic";
}

static void load_config_from_options(void)
{
	const char *pal = host_option("palette", "standard");
	bm26_cfg.palette      = (strcasecmp(pal, "z26") == 0) ? BM2600_PAL_Z26 : BM2600_PAL_STANDARD;
	bm26_cfg.tv_color     = opt_bool("tv_color", 1);
	bm26_cfg.left_diff_b  = opt_bool("left_diff_b", 1);
	bm26_cfg.right_diff_b = opt_bool("right_diff_b", 1);
	bm26_cfg.swap_ports   = opt_bool("swap_ports", 0);
	bm26_cfg.joy_mode[0]  = parse_joy_mode(host_option("joy1_mode", "auto"));
	bm26_cfg.joy_mode[1]  = parse_joy_mode(host_option("joy2_mode", "auto"));
	bm26_cfg.paddle_range = parse_paddle_range(host_option("paddle_range", "authentic"));
}

int bm2600_save_config(void)
{
	host_option_set("palette", bm26_cfg.palette == BM2600_PAL_Z26 ? "z26" : "standard");
	host_option_set("tv_color", bm26_cfg.tv_color ? "1" : "0");
	host_option_set("left_diff_b", bm26_cfg.left_diff_b ? "1" : "0");
	host_option_set("right_diff_b", bm26_cfg.right_diff_b ? "1" : "0");
	host_option_set("swap_ports", bm26_cfg.swap_ports ? "1" : "0");
	host_option_set("joy1_mode", joy_mode_str(bm26_cfg.joy_mode[0]));
	host_option_set("joy2_mode", joy_mode_str(bm26_cfg.joy_mode[1]));
	host_option_set("paddle_range", paddle_range_str(bm26_cfg.paddle_range));
	return host_options_save();
}

void bm2600_show_toast(const char *message)
{
	if (!message)
		return;
	snprintf(toast_msg, sizeof(toast_msg), "%s", message);
	toast_until = host_time() + 2.0;
}

void bm2600_pulse_console_reset(void)  { pulse_reset_frames = 12; }
void bm2600_pulse_console_select(void) { pulse_select_frames = 12; }

static void configure_stella_paddle_defaults(void)
{
	if (!st_console)
		return;
	if (st_console->controller(Controller::Left).type() == Controller::Paddles ||
	    st_console->controller(Controller::Right).type() == Controller::Paddles) {
		Paddles::setDigitalSensitivity(50);
		Paddles::setMouseSensitivity(5);
		if (st_console->controller(Controller::Left).type() == Controller::Paddles) {
			st_console->controller(Controller::Left).setMouseControl(
			    Controller::Paddles, 0, Controller::Paddles, 1);
		}
	}
}

static void apply_port_overrides_to_props(Properties &props)
{
	/* When the user explicitly forces a GPIO port to Paddles, override Stella's
	 * controller property so homebrew/unlisted paddle ROMs work seamlessly. */
	int left_gp  = bm26_cfg.swap_ports ? 1 : 0;
	int right_gp = bm26_cfg.swap_ports ? 0 : 1;
	if (bm26_cfg.joy_mode[left_gp] == BM26_GPIO_PADDLES)
		props.set(Controller_Left, "PADDLES");
	if (bm26_cfg.joy_mode[right_gp] == BM26_GPIO_PADDLES)
		props.set(Controller_Right, "PADDLES");
}

void bm2600_apply_controller_modes(void)
{
	bm2600_gpio_auto_reset(0);
	bm2600_gpio_auto_reset(1);
	if (!st_console || !st_has_base_props)
		return;
	Properties effective = st_base_props;
	apply_port_overrides_to_props(effective);
	st_console->setProperties(effective);
	st_console->reloadControllers();
	configure_stella_paddle_defaults();
}

/* ---- Palette & Video ---------------------------------------------------- */

void bm2600_apply_osd_palette(void)
{
	host_video_set_palette(BM26_COL_BG,     0x090D16);
	host_video_set_palette(BM26_COL_PANEL,  0x131B2E);
	host_video_set_palette(BM26_COL_BORDER, 0x3A4F7A);
	host_video_set_palette(BM26_COL_TEXT,   0xF2F6FF);
	host_video_set_palette(BM26_COL_MUTED,  0x9DB0D1);
	host_video_set_palette(BM26_COL_HEADER, 0x993318);
	host_video_set_palette(BM26_COL_SEL_BG, 0xB84A1E);
	host_video_set_palette(BM26_COL_ACCENT, 0xFFC845);
	host_video_set_palette(BM26_COL_OK,     0x4ADE80);
	host_video_set_palette(BM26_COL_WARN,   0xFF5C6C);
	host_video_update_palette();
}

void bm2600_apply_palette(void)
{
	if (!st_console) {
		bm2600_apply_osd_palette();
		return;
	}
	st_console->setPalette(bm26_cfg.palette == BM2600_PAL_Z26 ? "z26" : "standard");
	const uint32_t *pal = st_console->getPalette(0);
	if (!pal)
		return;
	cached_pal = pal;
	for (int i = 0; i < 256; i++)
		host_video_set_palette(i, pal[i] & 0x00FFFFFFu);
	host_video_update_palette();
}

static void sync_stella_palette_if_changed(void)
{
	if (!st_console)
		return;
	const uint32_t *pal = st_console->getPalette(0);
	if (!pal || pal == cached_pal)
		return;
	cached_pal = pal;
	for (int i = 0; i < 256; i++)
		host_video_set_palette(i, pal[i] & 0x00FFFFFFu);
	host_video_update_palette();
}

static void update_sync_mode(void);

static void measure_refresh_rate(void)
{
	enum { SKIP = 3, COUNT = 12 };
	double start = 0.0;
	char msg[64];

	for (int i = 0; i < SKIP + COUNT; i++) {
		host_video_present(1);
		if (i == SKIP - 1)
			start = host_time();
	}
	refresh_rate = COUNT / (host_time() - start);
	if (refresh_rate < 20.0 || refresh_rate > 240.0)
		refresh_rate = 60.0;
	refresh_measured = 1;
	snprintf(msg, sizeof(msg), "Display refresh rate: %.3f Hz", refresh_rate);
	host_log(msg);
}

static void reset_refresh_tracking(void)
{
	refresh_refined = 0;
	vbl_count = 0;
}

static void track_refresh_rate(void)
{
	double t = host_time();
	double period = 1.0 / refresh_rate;

	if (vbl_count == 0 || t - vbl_last > 1.5 * period || t - vbl_last < 0.5 * period) {
		vbl_window_start = t;
		vbl_count = 0;
	}
	vbl_last = t;
	vbl_count++;

	if (!refresh_refined && vbl_count >= 200) {
		double measured = (vbl_count - 1) / (vbl_last - vbl_window_start);
		if (measured > 20.0 && measured < 240.0) {
			char msg[64];
			refresh_rate = measured;
			refresh_refined = 1;
			snprintf(msg, sizeof(msg), "Refined display refresh rate: %.4f Hz", refresh_rate);
			host_log(msg);
			update_sync_mode();
		}
	}
}

static void update_sync_mode(void)
{
	const char *mode = host_option("vsync", "auto");
	double ratio = refresh_rate / target_fps;
	char msg[96];

	if (strcmp(mode, "off") == 0 || strcmp(mode, "0") == 0)
		vsync_lock = 0;
	else if (strcmp(mode, "on") == 0 || strcmp(mode, "1") == 0)
		vsync_lock = 1;
	else
		vsync_lock = (ratio > 0.98 && ratio < 1.02);

	snprintf(msg, sizeof(msg), "BM2600Pad: display %.2f Hz, 2600 %.2f Hz, %s",
	         refresh_rate, target_fps, vsync_lock ? "VSync locked" : "timer paced");
	host_log(msg);
}

static void set_active_view(int for_osd)
{
	if (for_osd) {
		osd_view_active = 1;
		last_view_w = 0;
		last_view_h = 0;
		bm2600_apply_osd_palette();
		host_video_set_view(0, 0, 320, 240, 4.0 / 3.0);
	} else {
		osd_view_active = 0;
		bm2600_apply_palette();
		int vw = (game_w * 2 <= BM2600_FB_WIDTH) ? (game_w * 2) : BM2600_FB_WIDTH;
		int vh = (game_h <= BM2600_FB_HEIGHT) ? game_h : BM2600_FB_HEIGHT;
		if (vw < 160) vw = 320;
		if (vh < 100) vh = 210;
		last_view_w = vw;
		last_view_h = vh;
		host_video_set_view(0, 0, vw, vh, 4.0 / 3.0);
	}
}

static void apply_display_rate(double fps)
{
	if (fps < 45.0 || fps > 65.0)
		fps = 59.92;
	target_fps = fps;
	if (host_display_match_rate(target_fps) || !refresh_measured) {
		reset_refresh_tracking();
		measure_refresh_rate();
	}
	update_sync_mode();
}

/* ---- Audio (DC blocker + phase-continuous DRC resampler) ---------------- */

static void dc_block_reset(void)
{
	dc_x_l = dc_y_l = 0;
	dc_x_r = dc_y_r = 0;
}

static void dc_block_filter(int16_t *buf, unsigned frames)
{
	int32_t xl_p = dc_x_l, yl_p = dc_y_l;
	int32_t xr_p = dc_x_r, yr_p = dc_y_r;
	for (unsigned i = 0; i < frames; i++) {
		int32_t xl = buf[i * 2 + 0];
		int32_t xr = buf[i * 2 + 1];
		int32_t yl = (int32_t)(xl - xl_p + (((int64_t)DC_BLOCK_R * yl_p) >> 16));
		int32_t yr = (int32_t)(xr - xr_p + (((int64_t)DC_BLOCK_R * yr_p) >> 16));
		if (yl > 32767) yl = 32767; else if (yl < -32768) yl = -32768;
		if (yr > 32767) yr = 32767; else if (yr < -32768) yr = -32768;
		buf[i * 2 + 0] = (int16_t)yl;
		buf[i * 2 + 1] = (int16_t)yr;
		xl_p = xl; yl_p = yl;
		xr_p = xr; yr_p = yr;
	}
	dc_x_l = xl_p; dc_y_l = yl_p;
	dc_x_r = xr_p; dc_y_r = yr_p;
}

static void audio_init(void)
{
	unsigned buf_ms = (unsigned)host_option_int("audio_buffer_ms", 40);
	unsigned min_ms = host_sound_min_buffer_ms();
	if (buf_ms < min_ms)
		buf_ms = min_ms;
	if (buf_ms < 20)
		buf_ms = 20;
	if (buf_ms > 150)
		buf_ms = 150;

	sound_hw_rate = host_sound_open(48000, 2, 48000 * buf_ms / 1000);
	if (sound_hw_rate == 0) {
		host_log("BM2600Pad: audio unavailable, running muted");
		return;
	}
	audio_sync_configure(&audio_sync, sound_hw_rate, host_sound_chunk_frames(), buf_ms);
	char msg[96];
	snprintf(msg, sizeof(msg), "BM2600Pad audio: %u Hz (target %u frames, chunk %u)",
	         sound_hw_rate, audio_sync.target_queued, audio_sync.chunk_frames);
	host_log(msg);
}

static void audio_feed_silence(void)
{
	if (sound_hw_rate == 0)
		return;
	unsigned queued = host_sound_queued_frames();
	if (queued >= audio_sync.target_queued)
		return;
	unsigned need = audio_sync.target_queued - queued;
	if (need > 1024)
		need = 1024;
	host_sound_write(audio_silence, need);
}

static void audio_output_frame(const int16_t *in_stereo, unsigned in_frames, double actual_fps)
{
	if (sound_hw_rate == 0 || in_frames == 0)
		return;
	if (actual_fps < 30.0 || actual_fps > 120.0)
		actual_fps = target_fps;

	double base_ratio = ((double)sound_hw_rate / (double)STELLA_AUDIO_RATE) *
	                    (target_fps / actual_fps);
	unsigned queued = host_sound_queued_frames();
	unsigned out_frames = audio_sync_resample(
	    &audio_sync, in_stereo, in_frames,
	    audio_out_stereo, AUDIO_MAX_OUT_FRAMES,
	    base_ratio, queued);
	if (out_frames > 0)
		host_sound_write(audio_out_stereo, out_frames);
}

/* ---- Cartridge loading (raw .a26/.bin/.rom and .zip) -------------------- */

static void unload_console(void)
{
	if (st_console) {
		delete st_console;
		st_console = NULL;
		st_cartridge = NULL;
	} else if (st_cartridge) {
		delete st_cartridge;
		st_cartridge = NULL;
	}
	if (st_settings) {
		delete st_settings;
		st_settings = NULL;
	}
	st_osystem.myConsole = NULL;
	st_has_base_props = 0;
	cached_pal = NULL;
	cart_loaded = 0;
}

static void derive_cart_names(const char *path)
{
	const char *base = strrchr(path, '/');
	base = base ? base + 1 : path;
	snprintf(cart_display_name, sizeof(cart_display_name), "%s", base);
	char *dot = strrchr(cart_display_name, '.');
	if (dot)
		*dot = '\0';

	size_t j = 0;
	for (size_t i = 0; cart_display_name[i] && j + 1 < sizeof(cart_state_base); i++) {
		char c = cart_display_name[i];
		if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
		    (c >= '0' && c <= '9') || c == '_' || c == '-')
			cart_state_base[j++] = c;
		else if (c == ' ')
			cart_state_base[j++] = '_';
	}
	if (j == 0)
		strcpy(cart_state_base, "cart");
	else
		cart_state_base[j] = '\0';
}

static int has_rom_ext(const char *name)
{
	const char *dot = strrchr(name, '.');
	if (!dot)
		return 0;
	return strcasecmp(dot, ".a26") == 0 ||
	       strcasecmp(dot, ".bin") == 0 ||
	       strcasecmp(dot, ".rom") == 0;
}

static uint8_t *load_rom_bytes(const char *path, size_t *out_size)
{
	FILE *fp = fopen(path, "rb");
	if (!fp)
		return NULL;
	if (fseek(fp, 0, SEEK_END) != 0) {
		fclose(fp);
		return NULL;
	}
	long sz = ftell(fp);
	if (sz < 2048 || sz > 2 * 1024 * 1024) {
		fclose(fp);
		return NULL;
	}
	rewind(fp);
	uint8_t *raw = (uint8_t *)malloc((size_t)sz);
	if (!raw) {
		fclose(fp);
		return NULL;
	}
	if (fread(raw, 1, (size_t)sz, fp) != (size_t)sz) {
		free(raw);
		fclose(fp);
		return NULL;
	}
	fclose(fp);

	/* If ZIP archive, extract the first .a26/.bin/.rom entry in memory. */
	const char *dot = strrchr(path, '.');
	if (dot && strcasecmp(dot, ".zip") == 0) {
		mz_zip_archive zip;
		memset(&zip, 0, sizeof(zip));
		if (!mz_zip_reader_init_mem(&zip, raw, (size_t)sz, 0)) {
			free(raw);
			return NULL;
		}
		mz_uint count = mz_zip_reader_get_num_files(&zip);
		uint8_t *extracted = NULL;
		size_t ext_size = 0;
		for (mz_uint i = 0; i < count; i++) {
			mz_zip_archive_file_stat st;
			if (!mz_zip_reader_file_stat(&zip, i, &st) || st.m_is_directory)
				continue;
			if (!has_rom_ext(st.m_filename))
				continue;
			if (st.m_uncomp_size < 2048 || st.m_uncomp_size > 512 * 1024)
				continue;
			extracted = (uint8_t *)mz_zip_reader_extract_to_heap(&zip, i, &ext_size, 0);
			if (extracted)
				break;
		}
		mz_zip_reader_end(&zip);
		free(raw);
		if (!extracted)
			return NULL;
		*out_size = ext_size;
		return extracted;
	}

	if ((size_t)sz > 512 * 1024) {
		free(raw);
		return NULL;
	}
	*out_size = (size_t)sz;
	return raw;
}

int bm2600_load_cart(const char *path)
{
	if (!path || path[0] == '\0')
		return 0;

	size_t rom_size = 0;
	uint8_t *rom_data = load_rom_bytes(path, &rom_size);
	if (!rom_data || rom_size < 2048) {
		free(rom_data);
		bm2600_show_toast("Failed to read ROM");
		return 0;
	}

	unload_console();

	string cartMD5 = MD5(rom_data, (uint32_t)rom_size);
	Properties props;
	st_osystem.propSet().getMD5(cartMD5, props);
	st_base_props = props;
	st_has_base_props = 1;
	apply_port_overrides_to_props(props);

	string cartType = props.get(Cartridge_Type);
	string cartId;
	st_settings = new Settings(&st_osystem);
	st_settings->setValue("romloadcount", false);
	st_settings->setValue("palette", bm26_cfg.palette == BM2600_PAL_Z26 ? "z26" : "standard");

	string cartPath(path);
	st_cartridge = Cartridge::create(rom_data, (uint32_t)rom_size, cartMD5,
	                                 cartType, cartId, st_osystem, *st_settings, cartPath);
	free(rom_data);

	if (!st_cartridge) {
		unload_console();
		bm2600_show_toast("Unsupported 2600 ROM");
		return 0;
	}

	st_console = new Console(&st_osystem, st_cartridge, props);
	st_osystem.myConsole = st_console;
	st_console->initializeVideo();
	st_console->initializeAudio();
	configure_stella_paddle_defaults();

	dc_block_reset();
	audio_sync_reset(&audio_sync);

	TIA &tia = st_console->tia();
	game_w = tia.width();
	game_h = tia.height();
	if (game_w <= 0 || game_w > 160) game_w = 160;
	if (game_h <= 0 || game_h > BM2600_FB_HEIGHT) game_h = 210;

	uint32_t fnum = st_console->getFramerateNum();
	uint32_t fden = st_console->getFramerateDen();
	double fps = (fnum > 0 && fden > 0) ? ((double)fnum / (double)fden) : 59.92;

	cart_loaded = 1;
	derive_cart_names(path);

	const ConsoleInfo &ci = st_console->about();
	snprintf(cart_info_str, sizeof(cart_info_str), "%s %s (%u KB)",
	         ci.DisplayFormat.c_str(), ci.BankSwitch.c_str(),
	         (unsigned)((rom_size + 1023) / 1024));

	apply_display_rate(fps);
	bm2600_apply_palette();
	if (!osd_view_active)
		set_active_view(0);

	char logmsg[160];
	snprintf(logmsg, sizeof(logmsg), "Loaded 2600 ROM: %s (%s, L=%s R=%s, %.2f Hz)",
	         cart_display_name, cart_info_str,
	         bm2600_cart_port_type(0), bm2600_cart_port_type(1), target_fps);
	host_log(logmsg);
	return 1;
}

void bm2600_reset_cart(void)
{
	if (!cart_loaded || !st_console)
		return;
	st_console->system().reset();
	dc_block_reset();
	audio_sync_reset(&audio_sync);
}

/* ---- Save States (/atari2600/states/) ----------------------------------- */

static void state_path(int slot, char *out, size_t out_size)
{
	if (slot < 0) slot = 0;
	if (slot > 9) slot = 9;
	snprintf(out, out_size, "/atari2600/states/%s.s%d", cart_state_base, slot);
}

int bm2600_save_state(int slot)
{
	if (!cart_loaded || !st_console)
		return 0;
	mkdir("/atari2600", 0755);
	mkdir("/atari2600/states", 0755);

	Serializer state;
	if (!st_state_mgr.saveState(state))
		return 0;
	string blob = state.get();
	if (blob.empty())
		return 0;

	char path[128];
	state_path(slot, path, sizeof(path));
	FILE *fp = fopen(path, "wb");
	if (!fp)
		return 0;
	int ok = (fwrite(blob.data(), 1, blob.size(), fp) == blob.size());
	fflush(fp);
	fsync(fileno(fp));
	fclose(fp);
	return ok;
}

int bm2600_load_state(int slot)
{
	if (!cart_loaded || !st_console)
		return 0;
	char path[128];
	state_path(slot, path, sizeof(path));
	FILE *fp = fopen(path, "rb");
	if (!fp)
		return 0;
	if (fseek(fp, 0, SEEK_END) != 0) {
		fclose(fp);
		return 0;
	}
	long sz = ftell(fp);
	if (sz <= 0 || sz > 2 * 1024 * 1024) {
		fclose(fp);
		return 0;
	}
	rewind(fp);
	string blob;
	blob.resize((size_t)sz);
	if (fread(&blob[0], 1, (size_t)sz, fp) != (size_t)sz) {
		fclose(fp);
		return 0;
	}
	fclose(fp);

	Serializer state;
	state.set(blob);
	int ok = st_state_mgr.loadState(state) ? 1 : 0;
	if (ok) {
		dc_block_reset();
		audio_sync_reset(&audio_sync);
		bm2600_apply_palette();
	}
	return ok;
}

/* ---- Status getters ----------------------------------------------------- */

int bm2600_is_cart_loaded(void) { return cart_loaded; }
const char *bm2600_cart_name(void) { return cart_display_name; }
const char *bm2600_cart_info(void) { return cart_info_str; }
double bm2600_target_fps(void) { return target_fps; }
double bm2600_display_hz(void) { return refresh_rate; }
int bm2600_vsync_locked(void) { return vsync_lock; }

const char *bm2600_cart_port_type(int port)
{
	if (!st_console)
		return "None";
	Controller::Jack jack = (port == 0) ? Controller::Left : Controller::Right;
	switch (st_console->controller(jack).type()) {
	case Controller::Paddles:     return "Paddles";
	case Controller::Joystick:    return "Joystick";
	case Controller::Driving:     return "Driving";
	case Controller::BoosterGrip: return "Booster";
	case Controller::Genesis:     return "Genesis";
	case Controller::Keyboard:    return "Keypad";
	case Controller::TrackBall22:
	case Controller::TrackBall80: return "TrakBall";
	default:                      return "Other";
	}
}

/* ---- Main loop (Core 1) ------------------------------------------------- */

static void copy_tia_to_fb(const uint8_t *src, int w, int h)
{
	if (w > 160) w = 160;
	if (h > BM2600_FB_HEIGHT) h = BM2600_FB_HEIGHT;
	for (int y = 0; y < h; y++) {
		const uint8_t *in = src + y * w;
		uint8_t *out = fb_pixels + y * fb_pitch;
		for (int x = 0; x < w; x++) {
			uint8_t px = in[x];
			out[x * 2 + 0] = px;
			out[x * 2 + 1] = px;
		}
	}
}

extern "C" void bm2600_main(void)
{
	host_log("BM2600Pad (Stella) core 1 starting");
	load_config_from_options();
	bm2600_input_init();
	bm2600_osd_init();

	if (host_video_init(BM2600_FB_WIDTH, BM2600_FB_HEIGHT, &fb_pixels, &fb_pitch) != 0) {
		host_log("BM2600Pad: failed to initialize video");
		for (;;)
			host_sleep_us(100000);
	}

	bm2600_apply_osd_palette();
	apply_display_rate(59.92);
	audio_init();

	const char *boot_cart = host_option("cart", "");
	if (boot_cart[0] != '\0' && bm2600_load_cart(boot_cart))
		bm2600_osd_close();
	else
		bm2600_osd_open_browser();

	double next_frame_time = host_time();
	double last_game_time = 0.0;
	double actual_fps = target_fps;

	for (;;) {
		handle_power_request();

		if (bm2600_osd_is_open()) {
			if (!osd_view_active)
				set_active_view(1);
			enum bm2600_nav nav = bm2600_input_poll_nav(bm2600_osd_is_test_mode());
			if (nav != BM26_NAV_NONE)
				bm2600_osd_handle_nav(nav);

			if (bm2600_osd_is_open()) {
				bm2600_osd_render(fb_pixels, fb_pitch, 0, 0, 320, 240);
				audio_feed_silence();
				host_video_present(1);
				track_refresh_rate();
				next_frame_time = host_time();
				last_game_time = 0.0;
				continue;
			}
			set_active_view(0);
			audio_sync_reset(&audio_sync);
			last_game_time = 0.0;
			actual_fps = target_fps;
		}

		if (cart_loaded && st_console) {
			int pr = 0, ps = 0;
			if (pulse_reset_frames > 0)  { pr = 1; pulse_reset_frames--; }
			if (pulse_select_frames > 0) { ps = 1; pulse_select_frames--; }

			enum bm2600_hotkey hk = bm2600_input_poll_game(&st_osystem, st_console, pr, ps);
			switch (hk) {
			case BM26_HK_MENU:
				bm2600_osd_open_menu();
				continue;
			case BM26_HK_TOGGLE_COLOR:
				bm26_cfg.tv_color = !bm26_cfg.tv_color;
				bm2600_show_toast(bm26_cfg.tv_color ? "TV Type: Color" : "TV Type: B&W");
				break;
			case BM26_HK_TOGGLE_LEFT_DIFF:
				bm26_cfg.left_diff_b = !bm26_cfg.left_diff_b;
				bm2600_show_toast(bm26_cfg.left_diff_b ? "Left Diff: B (Novice)" : "Left Diff: A (Pro)");
				break;
			case BM26_HK_TOGGLE_RIGHT_DIFF:
				bm26_cfg.right_diff_b = !bm26_cfg.right_diff_b;
				bm2600_show_toast(bm26_cfg.right_diff_b ? "Right Diff: B (Novice)" : "Right Diff: A (Pro)");
				break;
			case BM26_HK_QUICK_SAVE:
				if (bm2600_save_state(bm26_cfg.state_slot)) {
					char msg[32];
					snprintf(msg, sizeof(msg), "Saved Slot %d", bm26_cfg.state_slot);
					bm2600_show_toast(msg);
				} else {
					bm2600_show_toast("Save Failed");
				}
				break;
			case BM26_HK_QUICK_LOAD:
				if (bm2600_load_state(bm26_cfg.state_slot)) {
					char msg[32];
					snprintf(msg, sizeof(msg), "Loaded Slot %d", bm26_cfg.state_slot);
					bm2600_show_toast(msg);
				} else {
					bm2600_show_toast("No Saved State");
				}
				break;
			case BM26_HK_HARD_RESET:
				bm2600_reset_cart();
				bm2600_show_toast("Console Reset");
				break;
			case BM26_HK_POWER_OFF:
				bm2600_save_config();
				host_power_off();
				break;
			default:
				break;
			}

			double frame_now = host_time();
			if (last_game_time > 0.0) {
				double dt = frame_now - last_game_time;
				if (dt > 0.004 && dt < 0.100)
					actual_fps = actual_fps * 0.95 + (1.0 / dt) * 0.05;
			}
			last_game_time = frame_now;

			/* Latch polled input events (including direct GPIO paddles) into
			 * RIOT before emulating the frame. */
			st_console->riot().update();

			/* Emulate one Atari 2600 frame. */
			TIA &tia = st_console->tia();
			tia.update();

			/* Update dynamic frame height / rate if TIA auto-tuned scanlines. */
			int w = tia.width();
			int h = tia.height();
			if (w <= 0 || w > 160) w = 160;
			if (h <= 0) h = 210;
			if (h > BM2600_FB_HEIGHT) h = BM2600_FB_HEIGHT;
			if (w != game_w || h != game_h) {
				game_w = w;
				game_h = h;
				int vw = game_w * 2;
				if (vw != last_view_w || game_h != last_view_h) {
					last_view_w = vw;
					last_view_h = game_h;
					host_video_set_view(0, 0, vw, game_h, 4.0 / 3.0);
				}
			}

			sync_stella_palette_if_changed();
			copy_tia_to_fb(tia.currentFrameBuffer(), game_w, game_h);

			/* Generate exact TIA audio samples for this frame and resample. */
			uint32_t fnum = st_console->getFramerateNum();
			uint32_t fden = st_console->getFramerateDen();
			uint32_t tia_samples = (STELLA_AUDIO_RATE * (fden ? fden : 25u)) /
			                       (fnum ? fnum : 1498u);
			if (tia_samples > 1024)
				tia_samples = 1024;
			st_osystem.sound().processFragment(tia_audio_buf, tia_samples);
			dc_block_filter(tia_audio_buf, tia_samples);
			audio_output_frame(tia_audio_buf, tia_samples, actual_fps);

			if (toast_msg[0] != '\0' && host_time() < toast_until)
				bm2600_osd_draw_toast(fb_pixels, fb_pitch, 0, 0, game_w * 2, game_h, toast_msg);
			else
				toast_msg[0] = '\0';

			if (vsync_lock) {
				host_video_present(1);
				track_refresh_rate();
			} else {
				double period = 1.0 / target_fps;
				double now = host_time();
				next_frame_time += period;
				if (next_frame_time < now - period)
					next_frame_time = now;
				if (next_frame_time > now)
					host_sleep_us((unsigned)((next_frame_time - now) * 1000000.0));
				host_video_present(0);
			}
		} else {
			bm2600_osd_open_browser();
		}
	}
}
