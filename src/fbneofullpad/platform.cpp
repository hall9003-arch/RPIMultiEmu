/*
 * platform.cpp - FBNeoFullPad bare-metal libretro host for Full FinalBurn Neo
 * (Complete Romset: Arcade + Consoles & Home Computers) with RPi 4 / RPi 5 GPIO
 * Dual DE-9 joysticks, RP2040-Zero UART3/UART4 4-player paddles, per-game
 * configs, and 4 USB gamepads in RPIMultiEmu.
 *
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
 */

#include "bmfbneo.h"
#include "gamecfg.h"
#include "input.h"
#include "osd.h"
#include "../host.h"
#include "../av/audio_sync.h"
#include "libretro.h"

#include <ctype.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#ifndef FBNEOFULLPAD_VERSION
#define FBNEOFULLPAD_VERSION "1.0.0"
#endif

struct fbneofullpad_config bmfbf_cfg = {
	BMFBP_TATE_OFF,                       /* tate_mode */
	BMFBP_NEO_MVS,                        /* neogeo_mode */
	1,                                    /* diag_input (Hold Start) */
	100,                                  /* analog_speed (100%) */
	0,                                    /* swap_ports */
	0,                                    /* state_slot */
	{ BMFBP_GPIO_AUTO, BMFBP_GPIO_AUTO }, /* joy_mode[0..1] */
	BMFBP_PADDLE_ROUTE_AUTO,              /* paddle_route */
	BMFBP_PADDLE_RANGE_NORMAL,            /* paddle_range */
	0,                                    /* paddle_invert */
	BMFBP_SCREEN_SCALE_DEF                /* screen_scale (100%) */
};

/* Global defaults (from cmdline-fbneofullpad.txt + SD:/fbneofullpad.cfg) and
 * per-game override state for the currently loaded ROM
 * (/fbneofullpad/configs/<romname>.cfg). */
static struct fbneofullpad_config global_cfg;
static int game_cfg_active = 0;
static unsigned game_cfg_override_mask = 0;

/* Host RGB565 video buffer (640x480) */
static uint16_t *fb_pixels = 0;
static int fb_pitch_bytes = 0;
static int fb_pitch_pixels = 0;

/* Current game state */
static int game_loaded = 0;
static int core_shutdown_req = 0;
static char current_rom_path[256] = "";
static char current_rom_name[96] = "No game loaded";

/* Dynamic FBNeo port controller info advertised via RETRO_ENVIRONMENT_SET_CONTROLLER_INFO */
#define MAX_PORT_DEV_TYPES 12
struct port_dev_entry {
	char desc[48];
	unsigned id;
};
struct port_ctrl_caps {
	struct port_dev_entry types[MAX_PORT_DEV_TYPES];
	int count;
	unsigned default_id;
	unsigned mouse_ball_id;
	unsigned mouse_any_id;
	unsigned analog_id;
	int has_mouse_ball;
	int has_mouse_any;
	int has_analog;
};
#define APPLIED_DEV_UNKNOWN 0xFFFFFFFFu

static struct port_ctrl_caps port_caps[4];
static unsigned applied_port_dev[4] = {
	APPLIED_DEV_UNKNOWN, APPLIED_DEV_UNKNOWN,
	APPLIED_DEV_UNKNOWN, APPLIED_DEV_UNKNOWN
};

/* Video geometry & rotation reported by FBNeo */
static unsigned core_pixel_fmt = RETRO_PIXEL_FORMAT_RGB565;
static unsigned core_rotation = 0; /* 0=0, 1=90 CCW, 2=180, 3=270 CCW */
static int view_w = 320;
static int view_h = 224;
static double view_aspect = 4.0 / 3.0;
static double core_fps = 60.0;
static double core_sample_rate = 48000.0;
static int view_dirty = 1;
static int osd_view_active = 0;
static int options_dirty = 0;

/* Audio sync (DC-blocked DRC resampler -> 48 kHz HDMI/analog) */
static struct audio_sync_state audio_sync;
static int audio_open = 0;
static unsigned host_audio_rate = 48000;
static unsigned audio_buf_ms = 48;
static int16_t audio_out_buf[4096 * 2];
static float dc_prev_in[2] = { 0.0f, 0.0f };
static float dc_prev_out[2] = { 0.0f, 0.0f };

/* Toast notification */
static char toast_msg[64] = "";
static double toast_until = 0.0;

/* Pi 5 power-button request (checked in main loop) */
static volatile int request_power = -1;

extern "C" void bma_request_power(int power_off)
{
	request_power = power_off ? 1 : 0;
}

static void ensure_dir(const char *path)
{
	mkdir(path, 0777);
}

static int str_contains_ci(const char *haystack, const char *needle)
{
	if (!haystack || !needle || !*needle)
		return 0;
	size_t nlen = strlen(needle);
	for (const char *p = haystack; *p; p++) {
		size_t i = 0;
		while (i < nlen && p[i] &&
		       tolower((unsigned char)p[i]) == tolower((unsigned char)needle[i]))
			i++;
		if (i == nlen)
			return 1;
	}
	return 0;
}

static void reset_port_caps(void)
{
	memset(port_caps, 0, sizeof(port_caps));
	for (int p = 0; p < 4; p++) {
		port_caps[p].default_id = RETRO_DEVICE_JOYPAD;
		applied_port_dev[p] = APPLIED_DEV_UNKNOWN;
		fbneofullpad_input_set_port_paddle_mode(p, BMFBP_PORT_PADDLE_NONE);
	}
}

static void record_controller_info(const struct retro_controller_info *info)
{
	reset_port_caps();
	if (!info)
		return;
	for (int p = 0; p < 4; p++) {
		if (!info[p].types || info[p].num_types == 0)
			break;
		struct port_ctrl_caps *c = &port_caps[p];
		int first_joypad_set = 0;
		for (unsigned i = 0; i < info[p].num_types && c->count < MAX_PORT_DEV_TYPES; i++) {
			const struct retro_controller_description *d = &info[p].types[i];
			if (!d->desc)
				continue;
			struct port_dev_entry *e = &c->types[c->count++];
			snprintf(e->desc, sizeof(e->desc), "%.47s", d->desc);
			e->id = d->id;

			unsigned base = d->id & RETRO_DEVICE_MASK;
			if (!first_joypad_set && base == RETRO_DEVICE_JOYPAD) {
				c->default_id = d->id;
				first_joypad_set = 1;
			}
			if (str_contains_ci(d->desc, "ball")) {
				c->mouse_ball_id = d->id;
				c->has_mouse_ball = 1;
			}
			if (base == RETRO_DEVICE_MOUSE ||
			    str_contains_ci(d->desc, "mouse") ||
			    str_contains_ci(d->desc, "paddle") ||
			    str_contains_ci(d->desc, "spinner") ||
			    str_contains_ci(d->desc, "dial")) {
				if (!c->has_mouse_any) {
					c->mouse_any_id = d->id;
					c->has_mouse_any = 1;
				}
			}
			if (base == RETRO_DEVICE_ANALOG ||
			    str_contains_ci(d->desc, "analog")) {
				if (!c->has_analog) {
					c->analog_id = d->id;
					c->has_analog = 1;
				}
			}
		}
		/* Keep applied_port_dev[p] = APPLIED_DEV_UNKNOWN so sync_port_devices()
		 * always calls retro_set_controller_port_device() for the newly loaded
		 * game instead of assuming FBNeo reset its internal port device array. */
	}
}

static unsigned choose_port_device(int port, int *out_paddle_mode)
{
	const struct port_ctrl_caps *c = &port_caps[port];
	if (!fbneofullpad_player_paddle_active(port)) {
		if (out_paddle_mode)
			*out_paddle_mode = BMFBP_PORT_PADDLE_NONE;
		return c->default_id;
	}

	if (bmfbf_cfg.paddle_route == BMFBP_PADDLE_ROUTE_ANALOG) {
		if (out_paddle_mode)
			*out_paddle_mode = BMFBP_PORT_PADDLE_ANALOG;
		return c->has_analog ? c->analog_id : c->default_id;
	}

	/* Auto or Mouse/Spinner routing: prefer FBNeo's "Mouse (ball only)" so
	 * real CX30 paddle rotation drives 1:1 relative spinner/dial movement
	 * while RetroPad fire/start/coin buttons remain active, without leaking
	 * paddle pot position into RETRO_DEVICE_ANALOG. */
	if (c->has_mouse_ball) {
		if (out_paddle_mode)
			*out_paddle_mode = BMFBP_PORT_PADDLE_MOUSE;
		return c->mouse_ball_id;
	}
	if (c->has_mouse_any) {
		if (out_paddle_mode)
			*out_paddle_mode = BMFBP_PORT_PADDLE_MOUSE;
		return c->mouse_any_id;
	}
	if (bmfbf_cfg.paddle_route == BMFBP_PADDLE_ROUTE_AUTO && c->has_analog) {
		if (out_paddle_mode)
			*out_paddle_mode = BMFBP_PORT_PADDLE_ANALOG;
		return c->analog_id;
	}

	/* Standard digital joystick / gamepad game: keep paddles out of
	 * RETRO_DEVICE_ANALOG and RETRO_DEVICE_MOUSE so an off-center paddle
	 * knob never pulls Left/Right or overrides USB controllers. */
	if (out_paddle_mode)
		*out_paddle_mode = BMFBP_PORT_PADDLE_NONE;
	return c->default_id;
}

static void sync_port_devices(void)
{
	if (!game_loaded)
		return;
	for (int p = 0; p < 4; p++) {
		int paddle_mode = BMFBP_PORT_PADDLE_NONE;
		unsigned want = choose_port_device(p, &paddle_mode);
		fbneofullpad_input_set_port_paddle_mode(p, paddle_mode);
		if (want != applied_port_dev[p]) {
			retro_set_controller_port_device((unsigned)p, want);
			applied_port_dev[p] = want;
		}
	}
}

const char *fbneofullpad_port_device_desc(int port)
{
	if (port < 0 || port >= 4)
		return "None";
	unsigned id = applied_port_dev[port];
	if (id == APPLIED_DEV_UNKNOWN)
		return "None";
	const struct port_ctrl_caps *c = &port_caps[port];
	for (int i = 0; i < c->count; i++) {
		if (c->types[i].id == id)
			return c->types[i].desc;
	}
	unsigned base = id & RETRO_DEVICE_MASK;
	if (base == RETRO_DEVICE_MOUSE)  return "Mouse";
	if (base == RETRO_DEVICE_ANALOG) return "Analog";
	return "Classic";
}

void fbneofullpad_apply_controller_modes(void)
{
	fbneofullpad_gpio_auto_reset(0);
	fbneofullpad_gpio_auto_reset(1);
	fbneofullpad_gpio_auto_update();
	fbneofullpad_input_refresh_paddles();
	sync_port_devices();
}

static inline uint16_t xrgb8888_to_rgb565(uint32_t c)
{
	return (uint16_t)((((c >> 16) & 0xF8) << 8) |
	                  (((c >> 8) & 0xFC) << 3) |
	                  (((c) & 0xF8) >> 3));
}

static inline uint16_t rgb1555_to_rgb565(uint16_t c)
{
	unsigned r = (c >> 10) & 0x1F;
	unsigned g = (c >> 5) & 0x1F;
	unsigned b = c & 0x1F;
	return (uint16_t)((r << 11) | (g << 6) | ((g >> 4) << 5) | b);
}

static inline uint16_t read_src_rgb565(const uint8_t *row, int x,
                                       int is_32bit, int is_1555)
{
	if (is_32bit)
		return xrgb8888_to_rgb565(((const uint32_t *)row)[x]);
	if (is_1555)
		return rgb1555_to_rgb565(((const uint16_t *)row)[x]);
	return ((const uint16_t *)row)[x];
}

static void fbneofullpad_log_cb(enum retro_log_level level, const char *fmt, ...)
{
	if (level < RETRO_LOG_INFO)
		return;
	char buf[256];
	va_list ap;
	va_start(ap, fmt);
	vsnprintf(buf, sizeof(buf), fmt, ap);
	va_end(ap);
	size_t n = strlen(buf);
	while (n > 0 && (buf[n - 1] == '\n' || buf[n - 1] == '\r'))
		buf[--n] = '\0';
	if (n > 0)
		host_log(buf);
}

static char analog_speed_str[16] = "100%";

static bool fbneofullpad_environ_cb(unsigned cmd, void *data)
{
	switch (cmd) {
	case RETRO_ENVIRONMENT_GET_LOG_INTERFACE: {
		struct retro_log_callback *cb = (struct retro_log_callback *)data;
		if (cb) cb->log = fbneofullpad_log_cb;
		return true;
	}
	case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
		if (data)
			*(const char **)data = "/fbneofullpad/bios";
		return true;
	case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY:
		if (data)
			*(const char **)data = "/fbneofullpad/saves";
		return true;
	case RETRO_ENVIRONMENT_GET_CAN_DUPE:
		if (data) *(bool *)data = true;
		return true;
	case RETRO_ENVIRONMENT_GET_INPUT_BITMASKS:
		return true;
	case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT: {
		if (!data) return false;
		enum retro_pixel_format fmt = *(const enum retro_pixel_format *)data;
		if (fmt == RETRO_PIXEL_FORMAT_RGB565) {
			core_pixel_fmt = fmt;
			return true;
		}
		if (fmt == RETRO_PIXEL_FORMAT_0RGB1555) {
			core_pixel_fmt = fmt;
			return true;
		}
		return false;
	}
	case RETRO_ENVIRONMENT_SET_ROTATION:
		if (data) {
			core_rotation = (*(const unsigned *)data) & 3u;
			view_dirty = 1;
		}
		return true;
	case RETRO_ENVIRONMENT_SET_GEOMETRY: {
		const struct retro_game_geometry *geo =
			(const struct retro_game_geometry *)data;
		if (geo && geo->aspect_ratio > 0.1f) {
			view_aspect = (double)geo->aspect_ratio;
			view_dirty = 1;
		}
		return true;
	}
	case RETRO_ENVIRONMENT_SET_SYSTEM_AV_INFO: {
		const struct retro_system_av_info *av =
			(const struct retro_system_av_info *)data;
		if (av) {
			if (av->timing.fps > 20.0 && av->timing.fps < 120.0) {
				core_fps = av->timing.fps;
				host_display_match_rate(core_fps);
			}
			if (av->timing.sample_rate > 8000.0)
				core_sample_rate = av->timing.sample_rate;
			if (av->geometry.aspect_ratio > 0.1f) {
				view_aspect = (double)av->geometry.aspect_ratio;
				view_dirty = 1;
			}
		}
		return true;
	}
	case RETRO_ENVIRONMENT_SET_CONTROLLER_INFO:
		record_controller_info((const struct retro_controller_info *)data);
		return true;
	case RETRO_ENVIRONMENT_GET_VARIABLE: {
		struct retro_variable *var = (struct retro_variable *)data;
		if (!var || !var->key)
			return false;
		if (strcmp(var->key, "fbneo-neogeo-mode") == 0) {
			if (bmfbf_cfg.neogeo_mode == BMFBP_NEO_AES)
				var->value = "AES_EUR";
			else if (bmfbf_cfg.neogeo_mode == BMFBP_NEO_UNIBIOS)
				var->value = "UNIBIOS";
			else
				var->value = "MVS_EUR";
			return true;
		}
		if (strcmp(var->key, "fbneo-vertical-mode") == 0) {
			var->value = "disabled";
			return true;
		}
		if (strcmp(var->key, "fbneo-allow-depth-32") == 0) {
			var->value = "disabled";
			return true;
		}
		if (strcmp(var->key, "fbneo-samplerate") == 0) {
			var->value = "48000";
			return true;
		}
		if (strcmp(var->key, "fbneo-diagnostic-input") == 0) {
			var->value = bmfbf_cfg.diag_input ? "Hold Start" : "None";
			return true;
		}
		if (strcmp(var->key, "fbneo-analog-speed") == 0) {
			snprintf(analog_speed_str, sizeof(analog_speed_str), "%d%%",
			         bmfbf_cfg.analog_speed);
			var->value = analog_speed_str;
			return true;
		}
		if (strcmp(var->key, "fbneo-hiscores") == 0) {
			var->value = "enabled";
			return true;
		}
		if (strcmp(var->key, "fbneo-frameskip-type") == 0) {
			var->value = "disabled";
			return true;
		}
		if (strcmp(var->key, "fbneo-cpu-speed-adjust") == 0) {
			var->value = "100%";
			return true;
		}
		var->value = NULL;
		return false;
	}
	case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE:
		if (data) {
			*(bool *)data = (options_dirty != 0);
			options_dirty = 0;
		}
		return true;
	case RETRO_ENVIRONMENT_SET_MESSAGE: {
		const struct retro_message *m = (const struct retro_message *)data;
		if (m && m->msg)
			fbneofullpad_show_toast(m->msg);
		return true;
	}
	case RETRO_ENVIRONMENT_SET_MESSAGE_EXT: {
		const struct retro_message_ext *m = (const struct retro_message_ext *)data;
		if (m && m->msg)
			fbneofullpad_show_toast(m->msg);
		return true;
	}
	case RETRO_ENVIRONMENT_GET_MESSAGE_INTERFACE_VERSION:
		if (data) *(unsigned *)data = 1;
		return true;
	case RETRO_ENVIRONMENT_SHUTDOWN:
		core_shutdown_req = 1;
		return true;
	case RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME:
	case RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS:
	case RETRO_ENVIRONMENT_SET_VARIABLES:
	case RETRO_ENVIRONMENT_SET_CORE_OPTIONS:
	case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_V2:
	case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_DISPLAY:
	case RETRO_ENVIRONMENT_SET_SERIALIZATION_QUIRKS:
	case RETRO_ENVIRONMENT_SET_MEMORY_MAPS:
	case RETRO_ENVIRONMENT_SET_SUBSYSTEM_INFO:
	case RETRO_ENVIRONMENT_SET_PERFORMANCE_LEVEL:
		return true;
	default:
		return false;
	}
}

static double current_video_scale(void)
{
	int sc = bmfbf_cfg.screen_scale;
	if (sc < BMFBP_SCREEN_SCALE_MIN) sc = BMFBP_SCREEN_SCALE_MIN;
	if (sc > BMFBP_SCREEN_SCALE_MAX) sc = BMFBP_SCREEN_SCALE_MAX;
	return (double)sc / 100.0;
}

static unsigned effective_rotation(void)
{
	if (core_rotation == 1 || core_rotation == 3) {
		if (bmfbf_cfg.tate_mode == BMFBP_TATE_CW)
			return 0;
		if (bmfbf_cfg.tate_mode == BMFBP_TATE_CCW)
			return 2;
	}
	return core_rotation;
}

static void fbneofullpad_video_cb(const void *data, unsigned width, unsigned height,
                                  size_t pitch)
{
	if (!data || !fb_pixels || width == 0 || height == 0)
		return;

	int is_32bit = (pitch >= width * 4 && core_pixel_fmt == RETRO_PIXEL_FORMAT_RGB565 &&
	                width <= 320 && (pitch % 4 == 0) && pitch != width * 2);
	int is_1555 = (core_pixel_fmt == RETRO_PIXEL_FORMAT_0RGB1555);

	unsigned rot = effective_rotation();
	int rot_w = (rot == 1 || rot == 3) ? (int)height : (int)width;
	int rot_h = (rot == 1 || rot == 3) ? (int)width  : (int)height;

	int out_w = rot_w;
	int out_h = rot_h;
	int need_scale = (rot_w > FBNEOFULLPAD_MAX_W || rot_h > FBNEOFULLPAD_MAX_H);
	if (need_scale) {
		if (out_w > FBNEOFULLPAD_MAX_W) out_w = FBNEOFULLPAD_MAX_W;
		if (out_h > FBNEOFULLPAD_MAX_H) out_h = FBNEOFULLPAD_MAX_H;
	}

	const uint8_t *src_bytes = (const uint8_t *)data;
	int sw = (int)width;
	int sh = (int)height;

	if (!need_scale && rot == 0) {
		for (int y = 0; y < out_h; y++) {
			uint16_t *dst = fb_pixels + (size_t)y * fb_pitch_pixels;
			const uint8_t *row = src_bytes + (size_t)y * pitch;
			if (is_32bit) {
				const uint32_t *s32 = (const uint32_t *)row;
				for (int x = 0; x < out_w; x++)
					dst[x] = xrgb8888_to_rgb565(s32[x]);
			} else if (is_1555) {
				const uint16_t *s16 = (const uint16_t *)row;
				for (int x = 0; x < out_w; x++)
					dst[x] = rgb1555_to_rgb565(s16[x]);
			} else {
				memcpy(dst, row, (size_t)out_w * 2);
			}
		}
	} else if (!need_scale) {
		for (int y = 0; y < sh; y++) {
			const uint8_t *row = src_bytes + (size_t)y * pitch;
			const uint16_t *s16 = (const uint16_t *)row;
			const uint32_t *s32 = (const uint32_t *)row;
			for (int x = 0; x < sw; x++) {
				uint16_t px = is_32bit ? xrgb8888_to_rgb565(s32[x])
				            : is_1555  ? rgb1555_to_rgb565(s16[x])
				                       : s16[x];
				int dx, dy;
				if (rot == 1) {
					dx = y;
					dy = (sw - 1) - x;
				} else if (rot == 2) {
					dx = (sw - 1) - x;
					dy = (sh - 1) - y;
				} else {
					dx = (sh - 1) - y;
					dy = x;
				}
				if (dx >= 0 && dx < out_w && dy >= 0 && dy < out_h)
					fb_pixels[(size_t)dy * fb_pitch_pixels + dx] = px;
			}
		}
	} else {
		for (int dy = 0; dy < out_h; dy++) {
			uint16_t *dst = fb_pixels + (size_t)dy * fb_pitch_pixels;
			int ry = (dy * rot_h) / out_h;
			for (int dx = 0; dx < out_w; dx++) {
				int rx = (dx * rot_w) / out_w;
				int sx, sy;
				if (rot == 0) {
					sx = rx;
					sy = ry;
				} else if (rot == 1) {
					sx = (sw - 1) - ry;
					sy = rx;
				} else if (rot == 2) {
					sx = (sw - 1) - rx;
					sy = (sh - 1) - ry;
				} else {
					sx = ry;
					sy = (sh - 1) - rx;
				}
				const uint8_t *row = src_bytes + (size_t)sy * pitch;
				dst[dx] = read_src_rgb565(row, sx, is_32bit, is_1555);
			}
		}
	}

	if (out_w != view_w || out_h != view_h || view_dirty) {
		view_w = out_w;
		view_h = out_h;
		view_dirty = 0;
		double asp = (rot == 1 || rot == 3) ? (3.0 / 4.0) : (4.0 / 3.0);
		if (rot == 0 && view_aspect > 0.5 && view_aspect < 2.8)
			asp = view_aspect;
		if (!osd_view_active)
			host_video_set_view_scaled(0, 0, view_w, view_h, asp, current_video_scale());
	}

	if (toast_msg[0] && host_time() < toast_until) {
		fbneofullpad_osd_draw_toast(fb_pixels, fb_pitch_pixels, view_w, view_h, toast_msg);
	} else {
		toast_msg[0] = '\0';
	}
}

static size_t fbneofullpad_audio_batch_cb(const int16_t *data, size_t frames)
{
	if (!audio_open || !data || frames == 0)
		return frames;

	static int16_t dc_buf[4096 * 2];
	size_t todo = frames;
	const int16_t *src = data;

	while (todo > 0) {
		unsigned chunk = todo > 2048 ? 2048 : (unsigned)todo;
		for (unsigned i = 0; i < chunk; i++) {
			float in_l = (float)src[i * 2];
			float in_r = (float)src[i * 2 + 1];
			float out_l = in_l - dc_prev_in[0] + 0.995f * dc_prev_out[0];
			float out_r = in_r - dc_prev_in[1] + 0.995f * dc_prev_out[1];
			dc_prev_in[0] = in_l;  dc_prev_out[0] = out_l;
			dc_prev_in[1] = in_r;  dc_prev_out[1] = out_r;
			if (out_l > 32767.0f) out_l = 32767.0f;
			if (out_l < -32768.0f) out_l = -32768.0f;
			if (out_r > 32767.0f) out_r = 32767.0f;
			if (out_r < -32768.0f) out_r = -32768.0f;
			dc_buf[i * 2]     = (int16_t)out_l;
			dc_buf[i * 2 + 1] = (int16_t)out_r;
		}

		double base_ratio = (core_sample_rate > 1000.0)
			? ((double)host_audio_rate / core_sample_rate) : 1.0;
		unsigned out_frames = audio_sync_resample(
			&audio_sync,
			dc_buf, chunk,
			audio_out_buf, 4096,
			base_ratio,
			host_sound_queued_frames());

		if (out_frames > 0)
			host_sound_write(audio_out_buf, out_frames);

		src += (size_t)chunk * 2;
		todo -= chunk;
	}
	return frames;
}

static void fbneofullpad_audio_sample_cb(int16_t left, int16_t right)
{
	int16_t pair[2] = { left, right };
	fbneofullpad_audio_batch_cb(pair, 1);
}

static void fbneofullpad_input_poll_cb(void)
{
	/* Input already polled once per frame in fbneofullpad_input_poll_frame(). */
}

static int16_t fbneofullpad_input_state_cb(unsigned port, unsigned device,
                                           unsigned index, unsigned id)
{
	return fbneofullpad_input_state(port, device, index, id);
}

/* ---- Option parsing & persistence (BM800Pad / BM2600Pad compatible) ----- */

static void config_load(void)
{
	global_cfg.tate_mode     = host_option_int("tate_mode", BMFBP_TATE_OFF);
	if (global_cfg.tate_mode < BMFBP_TATE_OFF || global_cfg.tate_mode > BMFBP_TATE_CCW)
		global_cfg.tate_mode = BMFBP_TATE_OFF;
	global_cfg.neogeo_mode   = host_option_int("neogeo_mode", BMFBP_NEO_MVS);
	if (global_cfg.neogeo_mode < BMFBP_NEO_MVS || global_cfg.neogeo_mode > BMFBP_NEO_UNIBIOS)
		global_cfg.neogeo_mode = BMFBP_NEO_MVS;
	global_cfg.diag_input    = host_option_int("diag_input", 1) ? 1 : 0;
	global_cfg.analog_speed  = host_option_int("analog_speed", 100);
	if (global_cfg.analog_speed < 25 || global_cfg.analog_speed > 200)
		global_cfg.analog_speed = 100;
	global_cfg.swap_ports    = host_option_int("swap_ports", 0) ? 1 : 0;
	global_cfg.state_slot    = host_option_int("state_slot", 0);
	if (global_cfg.state_slot < 0 || global_cfg.state_slot > 9)
		global_cfg.state_slot = 0;
	global_cfg.joy_mode[0]   = fbneofullpad_parse_joy_mode(host_option("joy1_mode", "auto"));
	global_cfg.joy_mode[1]   = fbneofullpad_parse_joy_mode(host_option("joy2_mode", "auto"));
	global_cfg.paddle_route  = fbneofullpad_parse_paddle_route(host_option("paddle_mode", "auto"));
	global_cfg.paddle_range  = fbneofullpad_parse_paddle_range(host_option("paddle_range", "authentic"));
	global_cfg.paddle_invert = host_option_int("paddle_invert", 0) ? 1 : 0;
	{
		const char *scale_opt = host_option("screen_scale", NULL);
		if (!scale_opt || !*scale_opt)
			scale_opt = host_option("scale", "100");
		global_cfg.screen_scale = fbneofullpad_parse_screen_scale(scale_opt);
	}

	bmfbf_cfg = global_cfg;
	game_cfg_active = 0;
	game_cfg_override_mask = 0;
}

static int write_global_cfg_to_host(const struct fbneofullpad_config *cfg)
{
	char buf[16];
	snprintf(buf, sizeof(buf), "%d", cfg->tate_mode);
	host_option_set("tate_mode", buf);
	snprintf(buf, sizeof(buf), "%d", cfg->neogeo_mode);
	host_option_set("neogeo_mode", buf);
	snprintf(buf, sizeof(buf), "%d", cfg->diag_input);
	host_option_set("diag_input", buf);
	snprintf(buf, sizeof(buf), "%d", cfg->analog_speed);
	host_option_set("analog_speed", buf);
	snprintf(buf, sizeof(buf), "%d", cfg->swap_ports);
	host_option_set("swap_ports", buf);
	snprintf(buf, sizeof(buf), "%d", cfg->state_slot);
	host_option_set("state_slot", buf);
	host_option_set("joy1_mode", fbneofullpad_joy_mode_str(cfg->joy_mode[0]));
	host_option_set("joy2_mode", fbneofullpad_joy_mode_str(cfg->joy_mode[1]));
	host_option_set("paddle_mode", fbneofullpad_paddle_route_str(cfg->paddle_route));
	host_option_set("paddle_range", fbneofullpad_paddle_range_str(cfg->paddle_range));
	host_option_set("paddle_invert", cfg->paddle_invert ? "1" : "0");
	snprintf(buf, sizeof(buf), "%d", cfg->screen_scale);
	host_option_set("screen_scale", buf);
	return host_options_save();
}

int fbneofullpad_config_save(void)
{
	/* Safe for automatic saves (power-off / reboot): never leak active
	 * per-game overrides into global SD:/fbneofullpad.cfg. */
	if (!game_loaded)
		global_cfg = bmfbf_cfg;
	else
		global_cfg.state_slot = bmfbf_cfg.state_slot;
	return write_global_cfg_to_host(&global_cfg);
}

int fbneofullpad_config_save_global(void)
{
	if (!game_loaded || !game_cfg_active) {
		global_cfg = bmfbf_cfg;
	} else {
		/* Preserve per-game overridden keys in global_cfg while saving
		 * any other global adjustments made in the OSD. */
		if (!(game_cfg_override_mask & BMFBP_OVR_TATE))
			global_cfg.tate_mode = bmfbf_cfg.tate_mode;
		if (!(game_cfg_override_mask & BMFBP_OVR_NEOGEO))
			global_cfg.neogeo_mode = bmfbf_cfg.neogeo_mode;
		if (!(game_cfg_override_mask & BMFBP_OVR_DIAG))
			global_cfg.diag_input = bmfbf_cfg.diag_input;
		if (!(game_cfg_override_mask & BMFBP_OVR_ANALOG_SPEED))
			global_cfg.analog_speed = bmfbf_cfg.analog_speed;
		if (!(game_cfg_override_mask & BMFBP_OVR_SWAP_PORTS))
			global_cfg.swap_ports = bmfbf_cfg.swap_ports;
		if (!(game_cfg_override_mask & BMFBP_OVR_JOY1))
			global_cfg.joy_mode[0] = bmfbf_cfg.joy_mode[0];
		if (!(game_cfg_override_mask & BMFBP_OVR_JOY2))
			global_cfg.joy_mode[1] = bmfbf_cfg.joy_mode[1];
		if (!(game_cfg_override_mask & BMFBP_OVR_PADDLE_ROUTE))
			global_cfg.paddle_route = bmfbf_cfg.paddle_route;
		if (!(game_cfg_override_mask & BMFBP_OVR_PADDLE_RANGE))
			global_cfg.paddle_range = bmfbf_cfg.paddle_range;
		if (!(game_cfg_override_mask & BMFBP_OVR_PADDLE_INVERT))
			global_cfg.paddle_invert = bmfbf_cfg.paddle_invert;
		if (!(game_cfg_override_mask & BMFBP_OVR_SCREEN_SCALE))
			global_cfg.screen_scale = bmfbf_cfg.screen_scale;
		global_cfg.state_slot = bmfbf_cfg.state_slot;
	}
	return write_global_cfg_to_host(&global_cfg);
}

int fbneofullpad_game_config_is_active(void)
{
	return (game_loaded && game_cfg_active) ? 1 : 0;
}

int fbneofullpad_game_config_save(void)
{
	if (!game_loaded || !current_rom_name[0])
		return 0;
	if (!fbneofullpad_gamecfg_save(current_rom_name, &bmfbf_cfg))
		return 0;
	game_cfg_active = 1;
	game_cfg_override_mask =
		BMFBP_OVR_TATE | BMFBP_OVR_NEOGEO | BMFBP_OVR_DIAG |
		BMFBP_OVR_ANALOG_SPEED | BMFBP_OVR_SWAP_PORTS |
		BMFBP_OVR_JOY1 | BMFBP_OVR_JOY2 |
		BMFBP_OVR_PADDLE_ROUTE | BMFBP_OVR_PADDLE_RANGE |
		BMFBP_OVR_PADDLE_INVERT | BMFBP_OVR_SCREEN_SCALE;
	return 1;
}

int fbneofullpad_game_config_reset(void)
{
	if (!game_loaded || !current_rom_name[0])
		return 0;
	if (!fbneofullpad_gamecfg_delete(current_rom_name))
		return 0;
	int slot = bmfbf_cfg.state_slot;
	bmfbf_cfg = global_cfg;
	bmfbf_cfg.state_slot = slot;
	game_cfg_active = 0;
	game_cfg_override_mask = 0;
	fbneofullpad_apply_controller_modes();
	fbneofullpad_apply_video_scale();
	fbneofullpad_mark_options_dirty();
	return 1;
}

void fbneofullpad_show_toast(const char *msg)
{
	if (!msg) return;
	snprintf(toast_msg, sizeof(toast_msg), "%.63s", msg);
	toast_until = host_time() + 2.5;
}

void fbneofullpad_mark_options_dirty(void)
{
	options_dirty = 1;
	view_dirty = 1;
}

void fbneofullpad_apply_video_scale(void)
{
	view_dirty = 1;
	double sc = current_video_scale();
	if (osd_view_active) {
		host_video_set_view_scaled(0, 0, FBNEOFULLPAD_OSD_W, FBNEOFULLPAD_OSD_H,
		                           4.0 / 3.0, sc);
	} else {
		unsigned rot = effective_rotation();
		double asp = (rot == 1 || rot == 3) ? (3.0 / 4.0) : (4.0 / 3.0);
		if (rot == 0 && view_aspect > 0.5 && view_aspect < 2.8)
			asp = view_aspect;
		host_video_set_view_scaled(0, 0, view_w, view_h, asp, sc);
	}
}

void fbneofullpad_set_osd_mode(int active)
{
	osd_view_active = active;
	fbneofullpad_apply_video_scale();
}

int fbneofullpad_is_loaded(void)
{
	return game_loaded;
}

const char *fbneofullpad_get_rom_name(void)
{
	return current_rom_name;
}

void fbneofullpad_get_status(char *buf, int len)
{
	if (!game_loaded)
		snprintf(buf, (size_t)len, "FBNeoFullPad %s - Select a ROM", FBNEOFULLPAD_VERSION);
	else
		snprintf(buf, (size_t)len, "%.22s (%dx%d %.1fHz)",
		         current_rom_name, view_w, view_h, core_fps);
}

static void extract_rom_name(const char *path, char *out, size_t out_len)
{
	const char *base = strrchr(path, '/');
	base = base ? base + 1 : path;
	snprintf(out, out_len, "%s", base);
	char *dot = strrchr(out, '.');
	if (dot) *dot = '\0';
}

int fbneofullpad_load_rom(const char *path)
{
	if (!path || !*path)
		return 0;

	int saved_slot = bmfbf_cfg.state_slot;

	if (game_loaded) {
		for (int p = 0; p < 4; p++)
			retro_set_controller_port_device((unsigned)p, RETRO_DEVICE_JOYPAD);
		retro_unload_game();
		game_loaded = 0;
	}

	/* Load per-game settings (/fbneofullpad/configs/<romname>.cfg) on top of
	 * global_cfg BEFORE retro_load_game() so FBNeo core options (neogeo_mode,
	 * analog_speed, diag_input) apply immediately on initial boot. */
	char next_rom_name[96];
	extract_rom_name(path, next_rom_name, sizeof(next_rom_name));
	unsigned ovr_mask = 0;
	int has_game_cfg = fbneofullpad_gamecfg_load(next_rom_name, &global_cfg,
	                                             &bmfbf_cfg, &ovr_mask);
	bmfbf_cfg.state_slot = saved_slot;
	options_dirty = 1;

	core_shutdown_req = 0;
	core_pixel_fmt = RETRO_PIXEL_FORMAT_RGB565;
	core_rotation = 0;
	view_aspect = 4.0 / 3.0;
	core_fps = 60.0;
	core_sample_rate = 48000.0;
	view_dirty = 1;
	reset_port_caps();

	struct retro_game_info info;
	memset(&info, 0, sizeof(info));
	info.path = path;
	info.data = NULL;
	info.size = 0;
	info.meta = NULL;

	if (!retro_load_game(&info)) {
		bmfbf_cfg = global_cfg;
		bmfbf_cfg.state_slot = saved_slot;
		game_cfg_active = 0;
		game_cfg_override_mask = 0;
		host_log("FBNeoFullPad: retro_load_game failed");
		return 0;
	}

	game_loaded = 1;
	game_cfg_active = has_game_cfg;
	game_cfg_override_mask = ovr_mask;
	snprintf(current_rom_path, sizeof(current_rom_path), "%.255s", path);
	snprintf(current_rom_name, sizeof(current_rom_name), "%.95s", next_rom_name);

	struct retro_system_av_info av;
	memset(&av, 0, sizeof(av));
	retro_get_system_av_info(&av);
	if (av.timing.fps > 20.0 && av.timing.fps < 120.0)
		core_fps = av.timing.fps;
	if (av.timing.sample_rate > 8000.0)
		core_sample_rate = av.timing.sample_rate;
	if (av.geometry.aspect_ratio > 0.1f)
		view_aspect = (double)av.geometry.aspect_ratio;

	host_display_match_rate(core_fps);

	if (audio_open) {
		audio_sync_configure(&audio_sync, host_audio_rate,
		                     host_sound_chunk_frames(), audio_buf_ms);
		dc_prev_in[0] = dc_prev_in[1] = 0.0f;
		dc_prev_out[0] = dc_prev_out[1] = 0.0f;
	}

	/* Reset auto-detect overrides for the new game's joy_mode, poll GPIO
	 * paddles, and select the matching FBNeo port devices on frame 1. */
	fbneofullpad_gpio_auto_reset(0);
	fbneofullpad_gpio_auto_reset(1);
	fbneofullpad_input_poll_frame(0);
	sync_port_devices();

	if (fb_pixels)
		memset(fb_pixels, 0, (size_t)FBNEOFULLPAD_MAX_H * fb_pitch_bytes);

	if (has_game_cfg) {
		char toast[64];
		snprintf(toast, sizeof(toast), "%.48s [Game Cfg]", current_rom_name);
		fbneofullpad_show_toast(toast);
		host_log("FBNeoFullPad: loaded per-game config");
	} else {
		fbneofullpad_show_toast(current_rom_name);
	}
	return 1;
}

void fbneofullpad_reset(void)
{
	if (game_loaded) {
		for (int p = 0; p < 4; p++)
			applied_port_dev[p] = APPLIED_DEV_UNKNOWN;
		fbneofullpad_input_flush();
		fbneofullpad_input_poll_frame(0);
		sync_port_devices();
		retro_reset();
		fbneofullpad_show_toast("Game Reset");
	}
}

static void state_path(int slot, char *buf, size_t len)
{
	snprintf(buf, len, "/fbneofullpad/states/%.64s.s%d", current_rom_name, slot % 10);
}

int fbneofullpad_save_state(int slot)
{
	if (!game_loaded)
		return 0;
	size_t sz = retro_serialize_size();
	if (sz == 0)
		return 0;
	void *mem = malloc(sz);
	if (!mem)
		return 0;
	int ok = 0;
	if (retro_serialize(mem, sz)) {
		ensure_dir("/fbneofullpad");
		ensure_dir("/fbneofullpad/states");
		char p[256];
		state_path(slot, p, sizeof(p));
		FILE *f = fopen(p, "wb");
		if (f) {
			ok = (fwrite(mem, 1, sz, f) == sz);
			fclose(f);
		}
	}
	free(mem);
	return ok;
}

int fbneofullpad_load_state(int slot)
{
	if (!game_loaded)
		return 0;
	char p[256];
	state_path(slot, p, sizeof(p));
	FILE *f = fopen(p, "rb");
	if (!f)
		return 0;
	fseek(f, 0, SEEK_END);
	long fsz = ftell(f);
	fseek(f, 0, SEEK_SET);
	if (fsz <= 0) {
		fclose(f);
		return 0;
	}
	void *mem = malloc((size_t)fsz);
	if (!mem) {
		fclose(f);
		return 0;
	}
	int ok = 0;
	if (fread(mem, 1, (size_t)fsz, f) == (size_t)fsz) {
		ok = retro_unserialize(mem, (size_t)fsz) ? 1 : 0;
	}
	fclose(f);
	free(mem);
	return ok;
}

static void handle_power_request(void)
{
	if (request_power >= 0) {
		int power_off = request_power;
		request_power = -1;
		fbneofullpad_config_save();
		if (power_off)
			host_power_off();
		else
			host_reboot();
	}
}

void fbneofullpad_main(void)
{
	host_log("FBNeoFullPad (Full FinalBurn Neo + RPi 5 GPIO/4-Paddle) core 1 starting");
	config_load();
	reset_port_caps();

	/* Ensure structured RPIMultiEmu SD directories exist */
	ensure_dir("/fbneofullpad");
	ensure_dir("/fbneofullpad/roms");
	ensure_dir("/fbneofullpad/bios");
	ensure_dir("/fbneofullpad/bios/fbneo");
	ensure_dir("/fbneofullpad/states");
	ensure_dir("/fbneofullpad/saves");
	ensure_dir("/fbneofullpad/saves/fbneo");
	fbneofullpad_gamecfg_init_dir();

	if (host_video_init_rgb565(FBNEOFULLPAD_MAX_W, FBNEOFULLPAD_MAX_H,
	                           &fb_pixels, &fb_pitch_bytes) != 0) {
		host_log("FBNeoFullPad: host_video_init_rgb565 failed");
		for (;;)
			host_sleep_us(100000);
	}
	fb_pitch_pixels = fb_pitch_bytes / 2;

	/* Open 48 kHz stereo audio */
	unsigned min_ms = host_sound_min_buffer_ms();
	unsigned buf_ms = (unsigned)host_option_int("audio_buffer_ms", 48);
	if (buf_ms < min_ms) buf_ms = min_ms;
	if (buf_ms < 24) buf_ms = 24;
	audio_buf_ms = buf_ms;
	unsigned latency_frames = (48000 * buf_ms) / 1000;
	host_audio_rate = host_sound_open(48000, 2, latency_frames);
	if (host_audio_rate > 0) {
		audio_open = 1;
		audio_sync_configure(&audio_sync, host_audio_rate,
		                     host_sound_chunk_frames(), audio_buf_ms);
	}

	fbneofullpad_input_init();
	fbneofullpad_osd_init();

	/* Initialize full libretro FBNeo core */
	retro_set_environment(fbneofullpad_environ_cb);
	retro_set_video_refresh(fbneofullpad_video_cb);
	retro_set_audio_sample(fbneofullpad_audio_sample_cb);
	retro_set_audio_sample_batch(fbneofullpad_audio_batch_cb);
	retro_set_input_poll(fbneofullpad_input_poll_cb);
	retro_set_input_state(fbneofullpad_input_state_cb);
	retro_init();
	host_log("FBNeoFullPad: retro_init complete");

	/* Optional cmdline auto-boot ROM (e.g. rom=/fbneofullpad/roms/arkanoid.zip) */
	const char *auto_rom = host_option("rom", "");
	if (auto_rom && *auto_rom && fbneofullpad_load_rom(auto_rom)) {
		fbneofullpad_set_osd_mode(0);
	} else {
		fbneofullpad_osd_open();
	}

	for (;;) {
		handle_power_request();

		if (core_shutdown_req) {
			core_shutdown_req = 0;
			if (game_loaded) {
				for (int p = 0; p < 4; p++)
					retro_set_controller_port_device((unsigned)p, RETRO_DEVICE_JOYPAD);
				retro_unload_game();
				game_loaded = 0;
				reset_port_caps();
				int slot = bmfbf_cfg.state_slot;
				bmfbf_cfg = global_cfg;
				bmfbf_cfg.state_slot = slot;
				game_cfg_active = 0;
				game_cfg_override_mask = 0;
			}
			fbneofullpad_osd_open();
		}

		int osd_is_open = fbneofullpad_osd_is_open();
		fbneofullpad_input_poll_frame(osd_is_open);

		if (fbneofullpad_input_take_osd_toggle()) {
			if (osd_is_open)
				fbneofullpad_osd_close();
			else
				fbneofullpad_osd_open();
			osd_is_open = fbneofullpad_osd_is_open();
		}

		if (osd_is_open) {
			fbneofullpad_osd_frame(fb_pixels, fb_pitch_pixels);
			host_video_present(1);
			continue;
		}

		if (fbneofullpad_input_take_reset())
			fbneofullpad_reset();

		if (fbneofullpad_input_take_quick_save()) {
			if (fbneofullpad_save_state(bmfbf_cfg.state_slot))
				fbneofullpad_show_toast("State Saved");
			else
				fbneofullpad_show_toast("Save Failed");
		}
		if (fbneofullpad_input_take_quick_load()) {
			if (fbneofullpad_load_state(bmfbf_cfg.state_slot))
				fbneofullpad_show_toast("State Loaded");
			else
				fbneofullpad_show_toast("No Saved State");
		}

		if (game_loaded) {
			sync_port_devices();
			retro_run();
		}
		host_video_present(1);
	}

	if (game_loaded)
		retro_unload_game();
	retro_deinit();
}
