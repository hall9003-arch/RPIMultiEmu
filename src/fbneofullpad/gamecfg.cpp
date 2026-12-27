/*
 * gamecfg.cpp - Per-game configuration persistence (/fbneofullpad/configs/<romname>.cfg)
 * for FBNeoFullPad in RPIMultiEmu.
 *
 * Uses src/sdcard/sd_fs.h (FatFs directly on Pi 5, POSIX/mock in hostsim) so
 * directory creation, reads, writes, and file deletion work reliably without
 * Circle new_io limitations.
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

#include "gamecfg.h"
#include "../sdcard/sd_fs.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define GAMECFG_MAX_FILE_BYTES 4096

/* ---- Shared value parsers & formatters ---------------------------------- */

int fbneofullpad_parse_joy_mode(const char *v)
{
	if (!v) return BMFBP_GPIO_AUTO;
	if (strcasecmp(v, "paddles") == 0)  return BMFBP_GPIO_PADDLES;
	if (strcasecmp(v, "joystick") == 0) return BMFBP_GPIO_JOYSTICK;
	return BMFBP_GPIO_AUTO;
}

const char *fbneofullpad_joy_mode_str(int mode)
{
	if (mode == BMFBP_GPIO_PADDLES)  return "paddles";
	if (mode == BMFBP_GPIO_JOYSTICK) return "joystick";
	return "auto";
}

int fbneofullpad_parse_paddle_route(const char *v)
{
	if (!v) return BMFBP_PADDLE_ROUTE_AUTO;
	if (strcasecmp(v, "mouse") == 0 || strcasecmp(v, "spinner") == 0)
		return BMFBP_PADDLE_ROUTE_MOUSE;
	if (strcasecmp(v, "analog") == 0)
		return BMFBP_PADDLE_ROUTE_ANALOG;
	return BMFBP_PADDLE_ROUTE_AUTO;
}

const char *fbneofullpad_paddle_route_str(int r)
{
	if (r == BMFBP_PADDLE_ROUTE_MOUSE)  return "mouse";
	if (r == BMFBP_PADDLE_ROUTE_ANALOG) return "analog";
	return "auto";
}

int fbneofullpad_parse_paddle_range(const char *v)
{
	if (!v) return BMFBP_PADDLE_RANGE_NORMAL;
	if (strcasecmp(v, "wide") == 0 || strcasecmp(v, "fast") == 0)
		return BMFBP_PADDLE_RANGE_WIDE;
	if (strcasecmp(v, "tight") == 0 || strcasecmp(v, "fine") == 0)
		return BMFBP_PADDLE_RANGE_TIGHT;
	return BMFBP_PADDLE_RANGE_NORMAL;
}

const char *fbneofullpad_paddle_range_str(int r)
{
	if (r == BMFBP_PADDLE_RANGE_WIDE)  return "wide";
	if (r == BMFBP_PADDLE_RANGE_TIGHT) return "tight";
	return "authentic";
}

int fbneofullpad_parse_screen_scale(const char *v)
{
	if (!v || !*v)
		return BMFBP_SCREEN_SCALE_DEF;
	char *end = NULL;
	double d = strtod(v, &end);
	if (end == v)
		return BMFBP_SCREEN_SCALE_DEF;
	int pct;
	if (d > 0.0 && d <= 1.5)
		pct = (int)(d * 100.0 + 0.5);
	else
		pct = (int)(d + (d >= 0.0 ? 0.5 : -0.5));
	if (pct < BMFBP_SCREEN_SCALE_MIN)
		pct = BMFBP_SCREEN_SCALE_MIN;
	if (pct > BMFBP_SCREEN_SCALE_MAX)
		pct = BMFBP_SCREEN_SCALE_MAX;
	return pct;
}

static int parse_bool_val(const char *v)
{
	if (!v || !*v)
		return 0;
	if (strcasecmp(v, "1") == 0 || strcasecmp(v, "on") == 0 ||
	    strcasecmp(v, "true") == 0 || strcasecmp(v, "yes") == 0)
		return 1;
	return 0;
}

static char *trim_ws(char *s)
{
	while (*s == ' ' || *s == '\t')
		s++;
	char *end = s + strlen(s);
	while (end > s && (end[-1] == ' ' || end[-1] == '\t' ||
	                   end[-1] == '\r' || end[-1] == '\n'))
		*--end = '\0';
	return s;
}

/* ---- Directory & Path Helpers ------------------------------------------- */

void fbneofullpad_gamecfg_init_dir(void)
{
	int is_dir = 0;
	if (sd_stat(FBNEOFULLPAD_GAMECFG_DIR, NULL, &is_dir) == SD_OK && is_dir)
		return;

	if (sd_mkdir(FBNEOFULLPAD_ROOT_DIR) != SD_OK)
		return;
	if (sd_mkdir(FBNEOFULLPAD_GAMECFG_DIR) != SD_OK)
		return;

	/* Seed default per-game settings on first creation of /fbneofullpad/configs
	 * so existing SD cards upgrading fbneofullpad-rpi5.img also get Warlords
	 * tuned out of the box, without overwriting later user edits or deletions. */
	static const char warlords_cfg[] =
		"# FBNeoFullPad per-game settings for warlords\r\n"
		"# Overrides global settings in SD:/fbneofullpad.cfg while this game is loaded.\r\n"
		"paddle_range=wide\r\n";
	sd_write_file(FBNEOFULLPAD_GAMECFG_DIR "/warlords.cfg",
	              warlords_cfg, (int)(sizeof(warlords_cfg) - 1));

	static const char readme_txt[] =
		"Per-game settings: <romname>.cfg (saved from F1 OSD -> Save Game Settings).\r\n"
		"Games without a file here automatically use global defaults from /fbneofullpad.cfg.\r\n";
	sd_write_file(FBNEOFULLPAD_GAMECFG_DIR "/README.txt",
	              readme_txt, (int)(sizeof(readme_txt) - 1));
}

int fbneofullpad_gamecfg_path(const char *rom_name, char *out, size_t out_len)
{
	if (!rom_name || !*rom_name || !out || out_len < 32)
		return 0;

	/* Strip any leading path separators just in case */
	const char *base = rom_name;
	for (const char *p = rom_name; *p; p++) {
		if (*p == '/' || *p == '\\' || *p == ':')
			base = p + 1;
	}
	if (!*base || strcmp(base, ".") == 0 || strcmp(base, "..") == 0)
		return 0;

	char clean[65];
	size_t n = 0;
	for (const char *p = base; *p && n < sizeof(clean) - 1; p++) {
		unsigned char c = (unsigned char)*p;
		if (c < 32 || c == '/' || c == '\\' || c == ':' ||
		    c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|')
			clean[n++] = '_';
		else
			clean[n++] = (char)c;
	}
	clean[n] = '\0';
	if (n == 0 || strcmp(clean, ".") == 0 || strcmp(clean, "..") == 0)
		return 0;

	int written = snprintf(out, out_len, "%s/%s.cfg", FBNEOFULLPAD_GAMECFG_DIR, clean);
	return (written > 0 && (size_t)written < out_len) ? 1 : 0;
}

int fbneofullpad_gamecfg_exists(const char *rom_name)
{
	char path[128];
	if (!fbneofullpad_gamecfg_path(rom_name, path, sizeof(path)))
		return 0;
	int is_dir = 0;
	return (sd_stat(path, NULL, &is_dir) == SD_OK && !is_dir) ? 1 : 0;
}

/* ---- Load / Save / Delete ----------------------------------------------- */

static void apply_kv(const char *key, const char *val,
                     struct fbneofullpad_config *cfg, unsigned *mask)
{
	if (!key || !*key || !val)
		return;

	if (strcasecmp(key, "tate_mode") == 0) {
		int v = atoi(val);
		if (v >= BMFBP_TATE_OFF && v <= BMFBP_TATE_CCW) {
			cfg->tate_mode = v;
			*mask |= BMFBP_OVR_TATE;
		}
	} else if (strcasecmp(key, "neogeo_mode") == 0) {
		int v = atoi(val);
		if (v >= BMFBP_NEO_MVS && v <= BMFBP_NEO_UNIBIOS) {
			cfg->neogeo_mode = v;
			*mask |= BMFBP_OVR_NEOGEO;
		}
	} else if (strcasecmp(key, "diag_input") == 0) {
		cfg->diag_input = parse_bool_val(val);
		*mask |= BMFBP_OVR_DIAG;
	} else if (strcasecmp(key, "analog_speed") == 0) {
		int v = atoi(val);
		if (v >= 25 && v <= 200) {
			cfg->analog_speed = v;
			*mask |= BMFBP_OVR_ANALOG_SPEED;
		}
	} else if (strcasecmp(key, "swap_ports") == 0) {
		cfg->swap_ports = parse_bool_val(val);
		*mask |= BMFBP_OVR_SWAP_PORTS;
	} else if (strcasecmp(key, "joy1_mode") == 0) {
		cfg->joy_mode[0] = fbneofullpad_parse_joy_mode(val);
		*mask |= BMFBP_OVR_JOY1;
	} else if (strcasecmp(key, "joy2_mode") == 0) {
		cfg->joy_mode[1] = fbneofullpad_parse_joy_mode(val);
		*mask |= BMFBP_OVR_JOY2;
	} else if (strcasecmp(key, "paddle_mode") == 0) {
		cfg->paddle_route = fbneofullpad_parse_paddle_route(val);
		*mask |= BMFBP_OVR_PADDLE_ROUTE;
	} else if (strcasecmp(key, "paddle_range") == 0) {
		cfg->paddle_range = fbneofullpad_parse_paddle_range(val);
		*mask |= BMFBP_OVR_PADDLE_RANGE;
	} else if (strcasecmp(key, "paddle_invert") == 0) {
		cfg->paddle_invert = parse_bool_val(val);
		*mask |= BMFBP_OVR_PADDLE_INVERT;
	} else if (strcasecmp(key, "screen_scale") == 0 || strcasecmp(key, "scale") == 0) {
		cfg->screen_scale = fbneofullpad_parse_screen_scale(val);
		*mask |= BMFBP_OVR_SCREEN_SCALE;
	}
}

int fbneofullpad_gamecfg_load(const char *rom_name,
                              const struct fbneofullpad_config *global_cfg,
                              struct fbneofullpad_config *out_cfg,
                              unsigned *out_override_mask)
{
	if (out_cfg && global_cfg)
		*out_cfg = *global_cfg;
	if (out_override_mask)
		*out_override_mask = 0;
	if (!out_cfg || !global_cfg)
		return 0;

	char path[128];
	if (!fbneofullpad_gamecfg_path(rom_name, path, sizeof(path)))
		return 0;

	char buf[GAMECFG_MAX_FILE_BYTES];
	int len = sd_read_file(path, buf, (int)sizeof(buf));
	if (len < 0)
		return 0;

	unsigned mask = 0;
	char *p = buf;
	while (*p) {
		char *line = p;
		char *nl = strchr(p, '\n');
		if (nl) {
			*nl = '\0';
			p = nl + 1;
		} else {
			p += strlen(p);
		}

		char *name = trim_ws(line);
		if (*name == '\0' || *name == '#')
			continue;
		char *eq = strchr(name, '=');
		if (!eq)
			continue;
		*eq++ = '\0';
		apply_kv(trim_ws(name), trim_ws(eq), out_cfg, &mask);
	}

	if (out_override_mask)
		*out_override_mask = mask;
	return 1;
}

int fbneofullpad_gamecfg_save(const char *rom_name,
                              const struct fbneofullpad_config *cfg)
{
	if (!cfg)
		return 0;
	char path[128];
	if (!fbneofullpad_gamecfg_path(rom_name, path, sizeof(path)))
		return 0;

	if (sd_mkdir(FBNEOFULLPAD_ROOT_DIR) != SD_OK)
		return 0;
	if (sd_mkdir(FBNEOFULLPAD_GAMECFG_DIR) != SD_OK)
		return 0;

	char buf[1024];
	int n = snprintf(buf, sizeof(buf),
		"# FBNeoFullPad per-game settings for %.64s\r\n"
		"# Overrides global settings in SD:/fbneofullpad.cfg while this game is loaded.\r\n"
		"tate_mode=%d\r\n"
		"neogeo_mode=%d\r\n"
		"diag_input=%d\r\n"
		"analog_speed=%d\r\n"
		"swap_ports=%d\r\n"
		"joy1_mode=%s\r\n"
		"joy2_mode=%s\r\n"
		"paddle_mode=%s\r\n"
		"paddle_range=%s\r\n"
		"paddle_invert=%d\r\n"
		"screen_scale=%d\r\n",
		rom_name,
		cfg->tate_mode,
		cfg->neogeo_mode,
		cfg->diag_input ? 1 : 0,
		cfg->analog_speed,
		cfg->swap_ports ? 1 : 0,
		fbneofullpad_joy_mode_str(cfg->joy_mode[0]),
		fbneofullpad_joy_mode_str(cfg->joy_mode[1]),
		fbneofullpad_paddle_route_str(cfg->paddle_route),
		fbneofullpad_paddle_range_str(cfg->paddle_range),
		cfg->paddle_invert ? 1 : 0,
		cfg->screen_scale);

	if (n <= 0 || (size_t)n >= sizeof(buf))
		return 0;

	return sd_write_file(path, buf, n) == SD_OK ? 1 : 0;
}

int fbneofullpad_gamecfg_delete(const char *rom_name)
{
	char path[128];
	if (!fbneofullpad_gamecfg_path(rom_name, path, sizeof(path)))
		return 0;
	int rc = sd_unlink(path);
	return (rc == SD_OK || rc == SD_NOT_FOUND) ? 1 : 0;
}
