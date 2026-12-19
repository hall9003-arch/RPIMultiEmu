/*
 * platform.cpp - BMMAME2003 bare-metal libretro host for MAME 2003 (0.78 Arcade).
 *
 * BMMAME2003 - A bare metal MAME 2003 arcade emulator for Raspberry Pi 4 & 5
 * Part of the RPIMultiEmu project.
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
 * Note: The MAME 2003 (0.78) core itself is subject to its own non-commercial
 * license (see sdcard/licenses/MAME2003.txt).
 */

#include "bmmame2003.h"
#include "input.h"
#include "osd.h"
#include "../host.h"
#include "../av/audio_sync.h"
#include "libretro.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

struct bmmame2003_config bmmame_cfg = {
	BMMAME2003_TATE_OFF,    /* tate_mode */
	BMMAME2003_NEO_DEFAULT, /* neogeo_bios */
	1,                      /* skip_disclaimer */
	0,                      /* four_way */
	0,                      /* mame_menu */
	0,                      /* swap_ports */
	0                       /* state_slot */
};

/* Host RGB565 video buffer (640x480) */
static uint16_t *fb_pixels = 0;
static int fb_pitch_bytes = 0;
static int fb_pitch_pixels = 0;

/* Current game state */
static int game_loaded = 0;
static char current_rom_path[256] = "";
static char current_rom_name[96] = "No game loaded";

/* Video geometry & rotation reported by MAME 2003 */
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

/* Audio sync (DC-blocked DRC resampler -> 48 kHz HDMI/headphone) */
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
static volatile int power_off_requested = 0;

extern "C" void bma_request_power(int power_off)
{
	(void)power_off;
	power_off_requested = 1;
}

static void ensure_dir(const char *path)
{
	mkdir(path, 0777);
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

static void mame2003_log_cb(enum retro_log_level level, const char *fmt, ...)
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

static bool mame2003_environ_cb(unsigned cmd, void *data)
{
	switch (cmd) {
	case RETRO_ENVIRONMENT_GET_LOG_INTERFACE: {
		struct retro_log_callback *cb = (struct retro_log_callback *)data;
		if (cb) cb->log = mame2003_log_cb;
		return true;
	}
	case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
		if (data) *(const char **)data = "/mame2003/bios";
		return true;
	case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY:
		if (data) *(const char **)data = "/mame2003/saves";
		return true;
	case RETRO_ENVIRONMENT_GET_CAN_DUPE:
		if (data) *(bool *)data = true;
		return true;
	case RETRO_ENVIRONMENT_GET_INPUT_BITMASKS:
		return true;
	case RETRO_ENVIRONMENT_GET_CORE_OPTIONS_VERSION:
		if (data) *(unsigned *)data = 2;
		return true;
	case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT: {
		if (!data) return false;
		enum retro_pixel_format fmt = *(const enum retro_pixel_format *)data;
		if (fmt == RETRO_PIXEL_FORMAT_RGB565 ||
		    fmt == RETRO_PIXEL_FORMAT_XRGB8888 ||
		    fmt == RETRO_PIXEL_FORMAT_0RGB1555) {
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
			if (av->timing.sample_rate > 8000.0) {
				core_sample_rate = av->timing.sample_rate;
			}
			if (av->geometry.aspect_ratio > 0.1f) {
				view_aspect = (double)av->geometry.aspect_ratio;
				view_dirty = 1;
			}
		}
		return true;
	}
	case RETRO_ENVIRONMENT_GET_VARIABLE: {
		struct retro_variable *var = (struct retro_variable *)data;
		if (!var || !var->key)
			return false;
		if (strcmp(var->key, "mame2003_skip_disclaimer") == 0) {
			var->value = bmmame_cfg.skip_disclaimer ? "enabled" : "disabled";
			return true;
		}
		if (strcmp(var->key, "mame2003_skip_warnings") == 0) {
			var->value = bmmame_cfg.skip_disclaimer ? "enabled" : "disabled";
			return true;
		}
		if (strcmp(var->key, "mame2003_display_setup") == 0) {
			var->value = bmmame_cfg.mame_menu ? "enabled" : "disabled";
			return true;
		}
		if (strcmp(var->key, "mame2003_four_way_emulation") == 0) {
			var->value = bmmame_cfg.four_way ? "enabled" : "disabled";
			return true;
		}
		if (strcmp(var->key, "mame2003_neogeo_bios") == 0) {
			static const char *const neo_vals[BMMAME2003_NEO_COUNT] = {
				"default", "euro", "us", "asia-aes", "unibios33"
			};
			var->value = neo_vals[bmmame_cfg.neogeo_bios % BMMAME2003_NEO_COUNT];
			return true;
		}
		if (strcmp(var->key, "mame2003_tate_mode") == 0) {
			/* Keep core rotation standard; host handles TATE in video_cb. */
			var->value = "disabled";
			return true;
		}
		if (strcmp(var->key, "mame2003_sample_rate") == 0) {
			var->value = "48000";
			return true;
		}
		if (strcmp(var->key, "mame2003_frameskip") == 0) {
			var->value = "disabled";
			return true;
		}
		if (strcmp(var->key, "mame2003_vector_resolution") == 0) {
			var->value = "640x480";
			return true;
		}
		if (strcmp(var->key, "mame2003_core_sys_subfolder") == 0) {
			var->value = "enabled";
			return true;
		}
		if (strcmp(var->key, "mame2003_core_save_subfolder") == 0) {
			var->value = "enabled";
			return true;
		}
		if (strcmp(var->key, "mame2003_autosave_hiscore") == 0) {
			var->value = "default";
			return true;
		}
		if (strcmp(var->key, "mame2003_nvram_bootstraps") == 0) {
			var->value = "enabled";
			return true;
		}
		if (strcmp(var->key, "mame2003_dcs_speedhack") == 0) {
			var->value = "enabled";
			return true;
		}
		if (strcmp(var->key, "mame2003_mouse_device") == 0) {
			var->value = "mouse";
			return true;
		}
		if (strcmp(var->key, "mame2003_input_interface") == 0) {
			var->value = "simultaneous";
			return true;
		}
		if (strcmp(var->key, "mame2003_rstick_to_btns") == 0) {
			var->value = "enabled";
			return true;
		}
		if (strcmp(var->key, "mame2003_mame_remapping") == 0) {
			var->value = "enabled";
			return true;
		}
		if (strcmp(var->key, "mame2003_use_samples") == 0) {
			var->value = "enabled";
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
			bmmame2003_show_toast(m->msg);
		return true;
	}
	case RETRO_ENVIRONMENT_SET_MESSAGE_EXT: {
		const struct retro_message_ext *m = (const struct retro_message_ext *)data;
		if (m && m->msg)
			bmmame2003_show_toast(m->msg);
		return true;
	}
	case RETRO_ENVIRONMENT_GET_MESSAGE_INTERFACE_VERSION:
		if (data) *(unsigned *)data = 1;
		return true;
	case RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME:
	case RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS:
	case RETRO_ENVIRONMENT_SET_CONTROLLER_INFO:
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

static unsigned effective_rotation(void)
{
	/* core_rotation uses libretro CCW steps: 0=0, 1=90 CCW, 2=180, 3=270 CCW.
	 * When TATE mode is enabled for a vertical game, keep it unrotated (CW) or
	 * flipped 180 (CCW) so a rotated monitor fills edge-to-edge. */
	if (core_rotation == 1 || core_rotation == 3) {
		if (bmmame_cfg.tate_mode == BMMAME2003_TATE_CW)
			return 0;
		if (bmmame_cfg.tate_mode == BMMAME2003_TATE_CCW)
			return 2;
	}
	return core_rotation;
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

static void mame2003_video_cb(const void *data, unsigned width, unsigned height,
                              size_t pitch)
{
	if (!data || !fb_pixels || width == 0 || height == 0)
		return;

	int is_32bit = (core_pixel_fmt == RETRO_PIXEL_FORMAT_XRGB8888);
	int is_1555  = (core_pixel_fmt == RETRO_PIXEL_FORMAT_0RGB1555);

	unsigned rot = effective_rotation();
	int rot_w = (rot == 1 || rot == 3) ? (int)height : (int)width;
	int rot_h = (rot == 1 || rot == 3) ? (int)width  : (int)height;

	int out_w = rot_w;
	int out_h = rot_h;
	int need_scale = (rot_w > BMMAME2003_MAX_W || rot_h > BMMAME2003_MAX_H);
	if (need_scale) {
		if (out_w > BMMAME2003_MAX_W) out_w = BMMAME2003_MAX_W;
		if (out_h > BMMAME2003_MAX_H) out_h = BMMAME2003_MAX_H;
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
		/* Rotate 90 CCW (1), 180 (2), or 270 CCW / 90 CW (3) */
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
		/* Oversized source (e.g. wide multi-screen or tall rotated): fit into 640x480 */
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
			host_video_set_view(0, 0, view_w, view_h, asp);
	}

	if (toast_msg[0] && host_time() < toast_until) {
		bmmame2003_osd_draw_toast(fb_pixels, fb_pitch_pixels, view_w, view_h, toast_msg);
	} else {
		toast_msg[0] = '\0';
	}
}

static size_t mame2003_audio_batch_cb(const int16_t *data, size_t frames)
{
	if (!audio_open || !data || frames == 0)
		return frames;

	/* Apply lightweight DC blocker into a scratch copy and run
	 * drift-compensated resampling into host 48 kHz buffer. */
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

static void mame2003_audio_sample_cb(int16_t left, int16_t right)
{
	int16_t pair[2] = { left, right };
	mame2003_audio_batch_cb(pair, 1);
}

static void mame2003_input_poll_cb(void)
{
	/* Input already polled once per frame in bmmame2003_input_poll_frame(). */
}

static int16_t mame2003_input_state_cb(unsigned port, unsigned device,
                                       unsigned index, unsigned id)
{
	return bmmame2003_input_state(port, device, index, id);
}

static void config_load(void)
{
	bmmame_cfg.tate_mode       = host_option_int("tate_mode", BMMAME2003_TATE_OFF);
	bmmame_cfg.neogeo_bios     = host_option_int("neogeo_bios", BMMAME2003_NEO_DEFAULT);
	bmmame_cfg.skip_disclaimer = host_option_int("skip_disclaimer", 1);
	bmmame_cfg.four_way        = host_option_int("four_way", 0);
	bmmame_cfg.mame_menu       = 0;
	bmmame_cfg.swap_ports      = host_option_int("swap_ports", 0);
	bmmame_cfg.state_slot      = host_option_int("state_slot", 0);
	if (bmmame_cfg.neogeo_bios < 0 || bmmame_cfg.neogeo_bios >= BMMAME2003_NEO_COUNT)
		bmmame_cfg.neogeo_bios = BMMAME2003_NEO_DEFAULT;
	if (bmmame_cfg.state_slot < 0 || bmmame_cfg.state_slot > 9)
		bmmame_cfg.state_slot = 0;
}

void bmmame2003_config_save(void)
{
	char buf[16];
	snprintf(buf, sizeof(buf), "%d", bmmame_cfg.tate_mode);
	host_option_set("tate_mode", buf);
	snprintf(buf, sizeof(buf), "%d", bmmame_cfg.neogeo_bios);
	host_option_set("neogeo_bios", buf);
	snprintf(buf, sizeof(buf), "%d", bmmame_cfg.skip_disclaimer);
	host_option_set("skip_disclaimer", buf);
	snprintf(buf, sizeof(buf), "%d", bmmame_cfg.four_way);
	host_option_set("four_way", buf);
	snprintf(buf, sizeof(buf), "%d", bmmame_cfg.swap_ports);
	host_option_set("swap_ports", buf);
	snprintf(buf, sizeof(buf), "%d", bmmame_cfg.state_slot);
	host_option_set("state_slot", buf);
	host_options_save();
}

void bmmame2003_show_toast(const char *msg)
{
	if (!msg) return;
	snprintf(toast_msg, sizeof(toast_msg), "%.63s", msg);
	toast_until = host_time() + 2.5;
}

void bmmame2003_mark_options_dirty(void)
{
	options_dirty = 1;
	view_dirty = 1;
}

void bmmame2003_set_osd_mode(int active)
{
	osd_view_active = active;
	if (active) {
		host_video_set_view(0, 0, BMMAME2003_OSD_W, BMMAME2003_OSD_H, 4.0 / 3.0);
	} else {
		view_dirty = 1;
		unsigned rot = effective_rotation();
		double asp = (rot == 1 || rot == 3) ? (3.0 / 4.0) : (4.0 / 3.0);
		if (rot == 0 && view_aspect > 0.5 && view_aspect < 2.8)
			asp = view_aspect;
		host_video_set_view(0, 0, view_w, view_h, asp);
	}
}

int bmmame2003_is_loaded(void)
{
	return game_loaded;
}

const char *bmmame2003_get_rom_name(void)
{
	return current_rom_name;
}

void bmmame2003_get_status(char *buf, int len)
{
	if (!game_loaded)
		snprintf(buf, (size_t)len, "BMMAME2003 %s - Select a MAME 0.78 ROM", RPIMULTIEMU_VERSION);
	else
		snprintf(buf, (size_t)len, "%.24s (%dx%d %.1fHz)",
		         current_rom_name, view_w, view_h, core_fps);
}

int bmmame2003_load_rom(const char *path)
{
	if (!path || !*path)
		return 0;

	if (game_loaded) {
		retro_unload_game();
		game_loaded = 0;
	}

	core_pixel_fmt = RETRO_PIXEL_FORMAT_RGB565;
	core_rotation = 0;
	view_aspect = 4.0 / 3.0;
	core_fps = 60.0;
	core_sample_rate = 48000.0;
	view_dirty = 1;
	bmmame_cfg.mame_menu = 0;

	struct retro_game_info info;
	memset(&info, 0, sizeof(info));
	info.path = path;
	info.data = NULL;
	info.size = 0;
	info.meta = NULL;

	if (!retro_load_game(&info)) {
		host_log("BMMAME2003: retro_load_game failed");
		return 0;
	}

	game_loaded = 1;
	snprintf(current_rom_path, sizeof(current_rom_path), "%.255s", path);
	const char *base = strrchr(path, '/');
	base = base ? base + 1 : path;
	snprintf(current_rom_name, sizeof(current_rom_name), "%.95s", base);
	char *dot = strrchr(current_rom_name, '.');
	if (dot) *dot = '\0';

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

	/* Clear framebuffer before first frame */
	if (fb_pixels)
		memset(fb_pixels, 0, (size_t)BMMAME2003_MAX_H * fb_pitch_bytes);

	bmmame2003_show_toast(current_rom_name);
	return 1;
}

void bmmame2003_reset(void)
{
	if (game_loaded) {
		retro_reset();
		bmmame2003_show_toast("Game Reset");
	}
}

static void state_path(int slot, char *buf, size_t len)
{
	snprintf(buf, len, "/mame2003/states/%.64s.s%d", current_rom_name, slot % 10);
}

int bmmame2003_save_state(int slot)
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
		ensure_dir("/mame2003");
		ensure_dir("/mame2003/states");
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

int bmmame2003_load_state(int slot)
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

void bmmame2003_main(void)
{
	host_log("BMMAME2003 (MAME 2003 / 0.78 Arcade) core 1 starting");
	config_load();

	/* Ensure structured SD directories exist */
	ensure_dir("/mame2003");
	ensure_dir("/mame2003/bios");
	ensure_dir("/mame2003/bios/mame2003");
	ensure_dir("/mame2003/bios/mame2003/samples");
	ensure_dir("/mame2003/bios/mame2003/artwork");
	ensure_dir("/mame2003/roms");
	ensure_dir("/mame2003/states");
	ensure_dir("/mame2003/saves");
	ensure_dir("/mame2003/saves/mame2003");

	if (host_video_init_rgb565(BMMAME2003_MAX_W, BMMAME2003_MAX_H,
	                           &fb_pixels, &fb_pitch_bytes) != 0) {
		host_log("BMMAME2003: host_video_init_rgb565 failed");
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

	bmmame2003_input_init();
	bmmame2003_osd_init();

	/* Initialize libretro MAME 2003 core */
	retro_set_environment(mame2003_environ_cb);
	retro_set_video_refresh(mame2003_video_cb);
	retro_set_audio_sample(mame2003_audio_sample_cb);
	retro_set_audio_sample_batch(mame2003_audio_batch_cb);
	retro_set_input_poll(mame2003_input_poll_cb);
	retro_set_input_state(mame2003_input_state_cb);
	retro_init();
	host_log("BMMAME2003: retro_init complete");

	/* Optional cmdline auto-boot ROM (e.g. rom=/mame2003/roms/pacman.zip) */
	const char *auto_rom = host_option("rom", "");
	if (auto_rom && *auto_rom && bmmame2003_load_rom(auto_rom)) {
		bmmame2003_set_osd_mode(0);
	} else {
		bmmame2003_osd_open();
	}

	for (;;) {
		if (power_off_requested) {
			host_power_off();
			break;
		}

		int osd_is_open = bmmame2003_osd_is_open();
		bmmame2003_input_poll_frame(osd_is_open);

		if (bmmame2003_input_take_osd_toggle()) {
			if (osd_is_open)
				bmmame2003_osd_close();
			else
				bmmame2003_osd_open();
			osd_is_open = bmmame2003_osd_is_open();
		}

		if (osd_is_open) {
			bmmame2003_osd_frame(fb_pixels, fb_pitch_pixels);
			host_video_present(1);
			continue;
		}

		if (bmmame2003_input_take_reset())
			bmmame2003_reset();

		if (bmmame2003_input_take_quick_save()) {
			if (bmmame2003_save_state(bmmame_cfg.state_slot))
				bmmame2003_show_toast("State Saved");
			else
				bmmame2003_show_toast("Save Failed");
		}
		if (bmmame2003_input_take_quick_load()) {
			if (bmmame2003_load_state(bmmame_cfg.state_slot))
				bmmame2003_show_toast("State Loaded");
			else
				bmmame2003_show_toast("No Saved State");
		}

		if (game_loaded) {
			retro_run();
		}
		host_video_present(1);
	}

	if (game_loaded)
		retro_unload_game();
	retro_deinit();
}
