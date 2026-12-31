/*
 * osd.cpp - RGB565 on-screen menu, SD/USB full-romset browser, Controllers &
 * Paddles configuration (matching BM800Pad / BM2600Pad), and Live Controller
 * & 4-Paddle Test for FBNeoFullPad in RPIMultiEmu.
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

#include "osd.h"
#include "bmfbneo.h"
#include "input.h"
#include "../host.h"

#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#ifndef FBNEOFULLPAD_VERSION
#define FBNEOFULLPAD_VERSION "1.0.0"
#endif
#ifndef FBNEOFULLPAD_GIT
#define FBNEOFULLPAD_GIT "dev"
#endif

static const uint8_t font8x8[95][8] = {
	{0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, {0x18,0x3C,0x3C,0x18,0x18,0x00,0x18,0x00},
	{0x6C,0x6C,0x48,0x00,0x00,0x00,0x00,0x00}, {0x6C,0x6C,0xFE,0x6C,0xFE,0x6C,0x6C,0x00},
	{0x18,0x7E,0xC0,0x7C,0x06,0xFC,0x18,0x00}, {0x00,0xC6,0xCC,0x18,0x30,0x66,0xC6,0x00},
	{0x38,0x6C,0x38,0x76,0xDC,0xCC,0x76,0x00}, {0x30,0x30,0x60,0x00,0x00,0x00,0x00,0x00},
	{0x18,0x30,0x60,0x60,0x60,0x30,0x18,0x00}, {0x60,0x30,0x18,0x18,0x18,0x30,0x60,0x00},
	{0x00,0x66,0x3C,0xFF,0x3C,0x66,0x00,0x00}, {0x00,0x18,0x18,0x7E,0x18,0x18,0x00,0x00},
	{0x00,0x00,0x00,0x00,0x00,0x18,0x18,0x30}, {0x00,0x00,0x00,0x7E,0x00,0x00,0x00,0x00},
	{0x00,0x00,0x00,0x00,0x00,0x18,0x18,0x00}, {0x06,0x0C,0x18,0x30,0x60,0xC0,0x80,0x00},
	{0x7C,0xC6,0xCE,0xDE,0xF6,0xE6,0x7C,0x00}, {0x18,0x38,0x18,0x18,0x18,0x18,0x7E,0x00},
	{0x7C,0xC6,0x06,0x1C,0x30,0x60,0xFE,0x00}, {0x7C,0xC6,0x06,0x3C,0x06,0xC6,0x7C,0x00},
	{0x1C,0x3C,0x6C,0xCC,0xFE,0x0C,0x0C,0x00}, {0xFE,0xC0,0xFC,0x06,0x06,0xC6,0x7C,0x00},
	{0x38,0x60,0xC0,0xFC,0xC6,0xC6,0x7C,0x00}, {0xFE,0xC6,0x0C,0x18,0x30,0x30,0x30,0x00},
	{0x7C,0xC6,0xC6,0x7C,0xC6,0xC6,0x7C,0x00}, {0x7C,0xC6,0xC6,0x7E,0x06,0x0C,0x78,0x00},
	{0x00,0x18,0x18,0x00,0x00,0x18,0x18,0x00}, {0x00,0x18,0x18,0x00,0x00,0x18,0x18,0x30},
	{0x0C,0x18,0x30,0x60,0x30,0x18,0x0C,0x00}, {0x00,0x00,0x7E,0x00,0x7E,0x00,0x00,0x00},
	{0x60,0x30,0x18,0x0C,0x18,0x30,0x60,0x00}, {0x7C,0xC6,0x0C,0x18,0x18,0x00,0x18,0x00},
	{0x7C,0xC6,0xDE,0xDE,0xDC,0xC0,0x7C,0x00}, {0x38,0x6C,0xC6,0xFE,0xC6,0xC6,0xC6,0x00},
	{0xFC,0x66,0x66,0x7C,0x66,0x66,0xFC,0x00}, {0x3C,0x66,0xC0,0xC0,0xC0,0x66,0x3C,0x00},
	{0xF8,0x6C,0x66,0x66,0x66,0x6C,0xF8,0x00}, {0xFE,0x62,0x68,0x78,0x68,0x62,0xFE,0x00},
	{0xFE,0x62,0x68,0x78,0x68,0x60,0xF0,0x00}, {0x3C,0x66,0xC0,0xC0,0xCE,0x66,0x3E,0x00},
	{0xC6,0xC6,0xC6,0xFE,0xC6,0xC6,0xC6,0x00}, {0x3C,0x18,0x18,0x18,0x18,0x18,0x3C,0x00},
	{0x1E,0x0C,0x0C,0x0C,0xCC,0xCC,0x78,0x00}, {0xE6,0x66,0x6C,0x78,0x6C,0x66,0xE6,0x00},
	{0xF0,0x60,0x60,0x60,0x62,0x66,0xFE,0x00}, {0xC6,0xEE,0xFE,0xD6,0xC6,0xC6,0xC6,0x00},
	{0xC6,0xE6,0xF6,0xDE,0xCE,0xC6,0xC6,0x00}, {0x7C,0xC6,0xC6,0xC6,0xC6,0xC6,0x7C,0x00},
	{0xFC,0x66,0x66,0x7C,0x60,0x60,0xF0,0x00}, {0x7C,0xC6,0xC6,0xC6,0xD6,0xDE,0x7C,0x06},
	{0xFC,0x66,0x66,0x7C,0x6C,0x66,0xE6,0x00}, {0x7C,0xC6,0xE0,0x78,0x0E,0xC6,0x7C,0x00},
	{0x7E,0x5A,0x18,0x18,0x18,0x18,0x3C,0x00}, {0xC6,0xC6,0xC6,0xC6,0xC6,0xC6,0x7C,0x00},
	{0xC6,0xC6,0xC6,0xC6,0x6C,0x38,0x10,0x00}, {0xC6,0xC6,0xC6,0xD6,0xFE,0xEE,0xC6,0x00},
	{0xC6,0xC6,0x6C,0x38,0x6C,0xC6,0xC6,0x00}, {0x66,0x66,0x66,0x3C,0x18,0x18,0x3C,0x00},
	{0xFE,0xC6,0x0C,0x18,0x30,0x66,0xFE,0x00}, {0x3C,0x30,0x30,0x30,0x30,0x30,0x3C,0x00},
	{0xC0,0x60,0x30,0x18,0x0C,0x06,0x02,0x00}, {0x3C,0x0C,0x0C,0x0C,0x0C,0x0C,0x3C,0x00},
	{0x10,0x38,0x6C,0xC6,0x00,0x00,0x00,0x00}, {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0xFF},
	{0x30,0x18,0x0C,0x00,0x00,0x00,0x00,0x00}, {0x00,0x00,0x78,0x0C,0x7C,0xCC,0x76,0x00},
	{0xE0,0x60,0x7C,0x66,0x66,0x66,0xDC,0x00}, {0x00,0x00,0x7C,0xC6,0xC0,0xC6,0x7C,0x00},
	{0x1C,0x0C,0x7C,0xCC,0xCC,0xCC,0x76,0x00}, {0x00,0x00,0x7C,0xC6,0xFE,0xC0,0x7C,0x00},
	{0x38,0x6C,0x60,0xF8,0x60,0x60,0xF0,0x00}, {0x00,0x00,0x76,0xCC,0xCC,0x7C,0x0C,0x78},
	{0xE0,0x60,0x6C,0x76,0x66,0x66,0xE6,0x00}, {0x18,0x00,0x38,0x18,0x18,0x18,0x3C,0x00},
	{0x06,0x00,0x0E,0x06,0x06,0x66,0x66,0x3C}, {0xE0,0x60,0x66,0x6C,0x78,0x6C,0xE6,0x00},
	{0x38,0x18,0x18,0x18,0x18,0x18,0x3C,0x00}, {0x00,0x00,0xEC,0xFE,0xD6,0xD6,0xC6,0x00},
	{0x00,0x00,0xDC,0x66,0x66,0x66,0x66,0x00}, {0x00,0x00,0x7C,0xC6,0xC6,0xC6,0x7C,0x00},
	{0x00,0x00,0xDC,0x66,0x66,0x7C,0x60,0xF0}, {0x00,0x00,0x76,0xCC,0xCC,0x7C,0x0C,0x1E},
	{0x00,0x00,0xDC,0x76,0x60,0x60,0xF0,0x00}, {0x00,0x00,0x7C,0xC0,0x7C,0x06,0xFC,0x00},
	{0x30,0x30,0xFC,0x30,0x30,0x36,0x1C,0x00}, {0x00,0x00,0xCC,0xCC,0xCC,0xCC,0x76,0x00},
	{0x00,0x00,0xC6,0xC6,0xC6,0x6C,0x38,0x00}, {0x00,0x00,0xC6,0xD6,0xD6,0xFE,0x6C,0x00},
	{0x00,0x00,0xC6,0x6C,0x38,0x6C,0xC6,0x00}, {0x00,0x00,0xC6,0xC6,0xC6,0x7E,0x06,0x7C},
	{0x00,0x00,0xFE,0x0C,0x38,0x60,0xFE,0x00}, {0x0E,0x18,0x18,0x70,0x18,0x18,0x0E,0x00},
	{0x18,0x18,0x18,0x00,0x18,0x18,0x18,0x00}, {0x70,0x18,0x18,0x0E,0x18,0x18,0x70,0x00},
	{0x76,0xDC,0x00,0x00,0x00,0x00,0x00,0x00}
};

#define RGB565(r,g,b) ((uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | (((b) & 0xF8) >> 3)))

static const uint16_t COL_BG       = RGB565(12, 16, 30);
static const uint16_t COL_PANEL    = RGB565(20, 26, 46);
static const uint16_t COL_BORDER   = RGB565(120, 110, 220);
static const uint16_t COL_HEADER   = RGB565(96, 48, 176);
static const uint16_t COL_SELECT   = RGB565(220, 140, 24);
static const uint16_t COL_TEXT     = RGB565(240, 244, 255);
static const uint16_t COL_TEXT_SEL = RGB565(12, 14, 24);
static const uint16_t COL_DIM      = RGB565(145, 160, 190);
static const uint16_t COL_ACCENT   = RGB565(100, 220, 255);
static const uint16_t COL_OK       = RGB565(72, 232, 128);
static const uint16_t COL_BLACK    = RGB565(0, 0, 0);

enum osd_page {
	PAGE_MAIN = 0,
	PAGE_BROWSER,
	PAGE_CONTROLLERS,
	PAGE_CTRL_TEST,
	PAGE_ARCADE,
	PAGE_VIDEO,
	PAGE_AUDIO,
	PAGE_SYSTEM
};

#define MAX_ENTRIES  32768
#define NAME_MAX_LEN 96
#define VISIBLE_ROWS 16

struct dir_entry {
	char name[NAME_MAX_LEN];
	int is_dir; /* 0 = ROM file, 1 = subdir, 2 = volume root shortcut */
};

static int osd_open = 0;
static enum osd_page cur_page = PAGE_MAIN;
static int cur_sel = 0;
static int browse_scroll = 0;
static int browser_dirty = 1;
static int coin_player = 0; /* 0..3 for P1..P4 coin inject */
static char browse_dir[256] = "/fbneofullpad/roms";
static struct dir_entry *entries = NULL;
static int entry_cap = 0;
static int entry_count = 0;
static char status_banner[80] = "";

/* ---- Drawing primitives ------------------------------------------------- */

static void fill_rect(uint16_t *fb, int pitch, int w, int h,
                      int x, int y, int rw, int rh, uint16_t col)
{
	if (x < 0) { rw += x; x = 0; }
	if (y < 0) { rh += y; y = 0; }
	if (x + rw > w) rw = w - x;
	if (y + rh > h) rh = h - y;
	if (rw <= 0 || rh <= 0) return;
	for (int row = 0; row < rh; row++) {
		uint16_t *p = fb + (size_t)(y + row) * pitch + x;
		for (int col_i = 0; col_i < rw; col_i++)
			p[col_i] = col;
	}
}

static void draw_char(uint16_t *fb, int pitch, int w, int h,
                      int x, int y, char c, uint16_t fg)
{
	if (c < 32 || c > 126) c = '?';
	const uint8_t *g = font8x8[(unsigned char)c - 32];
	for (int r = 0; r < 8; r++) {
		int py = y + r;
		if (py < 0 || py >= h) continue;
		uint8_t bits = g[r];
		uint16_t *line = fb + (size_t)py * pitch;
		for (int col = 0; col < 8; col++) {
			if (bits & (0x80 >> col)) {
				int px = x + col;
				if (px >= 0 && px < w)
					line[px] = fg;
			}
		}
	}
}

static void draw_text(uint16_t *fb, int pitch, int w, int h,
                      int x, int y, const char *s, uint16_t fg, int max_chars)
{
	int n = 0;
	while (*s && (max_chars <= 0 || n < max_chars)) {
		draw_char(fb, pitch, w, h, x + n * 8, y, *s++, fg);
		n++;
	}
}

static void draw_pot_bar(uint16_t *fb, int pitch, int x, int y, int w, int pot)
{
	fill_rect(fb, pitch, FBNEOFULLPAD_OSD_W, FBNEOFULLPAD_OSD_H, x, y, w, 7, COL_BORDER);
	fill_rect(fb, pitch, FBNEOFULLPAD_OSD_W, FBNEOFULLPAD_OSD_H, x + 1, y + 1, w - 2, 5, COL_BG);
	if (pot >= 0) {
		if (pot > 228) pot = 228;
		/* POT 228 = full CCW (left), POT 0 = full CW (right) -> invert for L..R bar */
		int fill = ((228 - pot) * (w - 2) + 114) / 228;
		if (fill < 2) fill = 2;
		fill_rect(fb, pitch, FBNEOFULLPAD_OSD_W, FBNEOFULLPAD_OSD_H, x + 1, y + 1, fill, 5, COL_OK);
	}
}

void fbneofullpad_osd_draw_toast(uint16_t *fb, int pitch_pixels, int view_w,
                                 int view_h, const char *text)
{
	if (!text || !*text || view_w < 64 || view_h < 32)
		return;
	int max_c = (view_w - 16) / 8;
	if (max_c < 4) return;
	int len = (int)strlen(text);
	if (len > max_c) len = max_c;
	int bw = len * 8 + 10;
	int bh = 14;
	int bx = (view_w - bw) / 2;
	int by = view_h - bh - 6;
	fill_rect(fb, pitch_pixels, view_w, view_h, bx - 1, by - 1, bw + 2, bh + 2, COL_BORDER);
	fill_rect(fb, pitch_pixels, view_w, view_h, bx, by, bw, bh, COL_BLACK);
	draw_text(fb, pitch_pixels, view_w, view_h, bx + 5, by + 3, text, COL_TEXT, len);
}

/* ---- Helpers ------------------------------------------------------------ */

static int option_bool(const char *name, int def)
{
	const char *v = host_option(name, def ? "1" : "0");
	return strcmp(v, "1") == 0 || strcmp(v, "on") == 0 ||
	       strcmp(v, "true") == 0 || strcmp(v, "yes") == 0;
}

static void toggle_host_bool(const char *name, int def)
{
	host_option_set(name, option_bool(name, def) ? "0" : "1");
}

static void cycle_option(const char *name, const char *def,
                         const char *const *vals, int count, int dir)
{
	const char *cur = host_option(name, def);
	int idx = 0;
	for (int i = 0; i < count; i++) {
		if (strcasecmp(cur, vals[i]) == 0) {
			idx = i;
			break;
		}
	}
	idx = (idx + dir + count) % count;
	host_option_set(name, vals[idx]);
}

static void format_gpio_mode_label(int port, char *out, size_t size)
{
	int mode = bmfbf_cfg.joy_mode[port];
	if (mode == BMFBP_GPIO_AUTO) {
		int is_pad = fbneofullpad_gpio_port_paddles(port);
		snprintf(out, size, "%s", is_pad ? "Auto (Paddles)" : "Auto (Joystick)");
	} else if (mode == BMFBP_GPIO_PADDLES) {
		snprintf(out, size, "Paddles");
	} else {
		snprintf(out, size, "Joystick");
	}
}

static const char *paddle_route_label(int r)
{
	if (r == BMFBP_PADDLE_ROUTE_MOUSE)  return "Mouse/Spinner";
	if (r == BMFBP_PADDLE_ROUTE_ANALOG) return "Analog Axis";
	return "Auto";
}

static const char *paddle_range_label(int r)
{
	if (r == BMFBP_PADDLE_RANGE_WIDE) return "Wide (1.35x)";
	return "Normal (1.0x)";
}

static int dir_exists(const char *path)
{
	struct stat st;
	return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

/* ---- ROM / ISO Browser -------------------------------------------------- */

static int is_fbneo_rom_ext(const char *name)
{
	const char *dot = strrchr(name, '.');
	if (!dot) return 0;
	return strcasecmp(dot, ".zip") == 0 ||
	       strcasecmp(dot, ".7z")  == 0 ||
	       strcasecmp(dot, ".cue") == 0 ||
	       strcasecmp(dot, ".ccd") == 0 ||
	       strcasecmp(dot, ".chd") == 0 ||
	       strcasecmp(dot, ".m3u") == 0;
}

static int is_bios_only_zip(const char *name)
{
	static const char *const bios_zips[] = {
		"neogeo.zip", "neocdz.zip", "pgm.zip", "qsound.zip", "qsound_hle.zip",
		"skns.zip", "decocass.zip", "isgsm.zip", "midssio.zip",
		"namcoc69.zip", "namcoc70.zip", "namcoc75.zip", "nmk004.zip",
		"ym2608.zip", "cchip.zip", "bubsys.zip", "hng64.zip",
		"coleco.zip", "fdsbios.zip", "msx.zip", "channelf.zip",
		"spec128.zip", "spec48k.zip", "ngp.zip", "gbabios.zip",
		NULL
	};
	for (int i = 0; bios_zips[i]; i++) {
		if (strcasecmp(name, bios_zips[i]) == 0)
			return 1;
	}
	return 0;
}

static int entry_cmp(const void *a, const void *b)
{
	const struct dir_entry *ea = (const struct dir_entry *)a;
	const struct dir_entry *eb = (const struct dir_entry *)b;
	if (strcmp(ea->name, "..") == 0) return -1;
	if (strcmp(eb->name, "..") == 0) return 1;
	if (ea->is_dir != eb->is_dir)
		return ea->is_dir ? -1 : 1;
	return strcasecmp(ea->name, eb->name);
}

static void add_entry(const char *name, int is_dir)
{
	if (entry_count >= MAX_ENTRIES)
		return;
	if (entry_count >= entry_cap) {
		int next_cap = entry_cap > 0 ? entry_cap * 2 : 1024;
		if (next_cap > MAX_ENTRIES)
			next_cap = MAX_ENTRIES;
		struct dir_entry *next = (struct dir_entry *)realloc(
			entries, (size_t)next_cap * sizeof(struct dir_entry));
		if (!next)
			return;
		entries = next;
		entry_cap = next_cap;
	}
	snprintf(entries[entry_count].name, NAME_MAX_LEN, "%.95s", name);
	entries[entry_count].is_dir = is_dir;
	entry_count++;
}

static void scan_directory(void)
{
	entry_count = 0;
	cur_sel = 0;
	browse_scroll = 0;
	browser_dirty = 0;

	if (strcmp(browse_dir, "__VOLUMES__") == 0) {
		add_entry("SD:/fbneofullpad/roms", 2);
		add_entry("SD:/", 2);
		for (int i = 0; i < HOST_USB_STICKS; i++) {
			if (host_usb_stick(i) != 0) {
				const char *r = host_usb_root(i);
				if (r) add_entry(r, 2);
			}
		}
		return;
	}

	DIR *d = opendir(browse_dir);
	if (!d) {
		strcpy(browse_dir, "/");
		d = opendir(browse_dir);
	}

	add_entry("..", 1);
	if (!d)
		return;

	struct dirent *de;
	while ((de = readdir(d)) != NULL && entry_count < MAX_ENTRIES) {
		if (de->d_name[0] == '.')
			continue;
		char full[512];
		size_t dl = strlen(browse_dir);
		if (dl > 0 && browse_dir[dl - 1] == '/')
			snprintf(full, sizeof(full), "%.255s%.255s", browse_dir, de->d_name);
		else
			snprintf(full, sizeof(full), "%.255s/%.255s", browse_dir, de->d_name);

		struct stat st;
		int is_dir = (stat(full, &st) == 0 && S_ISDIR(st.st_mode));
		if (is_dir) {
			add_entry(de->d_name, 1);
		} else if (is_fbneo_rom_ext(de->d_name) && !is_bios_only_zip(de->d_name)) {
			add_entry(de->d_name, 0);
		}
	}
	closedir(d);

	if (entry_count > 1)
		qsort(entries, (size_t)entry_count, sizeof(entries[0]), entry_cmp);
}

static void navigate_up_dir(void)
{
	if (strcmp(browse_dir, "__VOLUMES__") == 0) {
		cur_page = PAGE_MAIN;
		cur_sel = 0;
		return;
	}
	size_t len = strlen(browse_dir);
	if (strcmp(browse_dir, "/") == 0 ||
	    (len >= 2 && browse_dir[len - 2] == ':' && browse_dir[len - 1] == '/')) {
		strcpy(browse_dir, "__VOLUMES__");
		browser_dirty = 1;
		return;
	}
	char *slash = strrchr(browse_dir, '/');
	if (!slash || slash == browse_dir) {
		strcpy(browse_dir, "/");
	} else if (slash > browse_dir && *(slash - 1) == ':') {
		*(slash + 1) = '\0';
	} else {
		*slash = '\0';
	}
	browser_dirty = 1;
}

/* ---- Lifecycle ---------------------------------------------------------- */

void fbneofullpad_osd_init(void)
{
	osd_open = 0;
	cur_page = PAGE_MAIN;
	cur_sel = 0;
	coin_player = 0;
	browser_dirty = 1;
	if (dir_exists("/fbneofullpad/roms"))
		strcpy(browse_dir, "/fbneofullpad/roms");
	else
		strcpy(browse_dir, "/");
	status_banner[0] = '\0';
}

void fbneofullpad_osd_open(void)
{
	osd_open = 1;
	cur_page = PAGE_MAIN;
	cur_sel = 0;
	status_banner[0] = '\0';
	fbneofullpad_input_flush();
	fbneofullpad_set_osd_mode(1);
}

void fbneofullpad_osd_close(void)
{
	if (!fbneofullpad_is_loaded())
		return;
	osd_open = 0;
	status_banner[0] = '\0';
	fbneofullpad_input_flush();
	fbneofullpad_set_osd_mode(0);
}

int fbneofullpad_osd_is_open(void)      { return osd_open; }
int fbneofullpad_osd_is_test_mode(void) { return osd_open && cur_page == PAGE_CTRL_TEST; }

/* ---- Page Actions ------------------------------------------------------- */

static int main_item_count(void)
{
	return fbneofullpad_is_loaded() ? 14 : 7;
}

static void handle_main_action(enum fbneofullpad_nav nav)
{
	int loaded = fbneofullpad_is_loaded();
	int count = main_item_count();
	status_banner[0] = '\0';

	if (nav == BMFBP_NAV_UP) {
		cur_sel = (cur_sel + count - 1) % count;
		return;
	}
	if (nav == BMFBP_NAV_DOWN) {
		cur_sel = (cur_sel + 1) % count;
		return;
	}
	if (nav == BMFBP_NAV_BACK || nav == BMFBP_NAV_MENU) {
		if (loaded) fbneofullpad_osd_close();
		return;
	}

	if (!loaded) {
		if (nav != BMFBP_NAV_ACCEPT) return;
		switch (cur_sel) {
		case 0: cur_page = PAGE_BROWSER; browser_dirty = 1; break;
		case 1: cur_page = PAGE_CONTROLLERS; cur_sel = 0; break;
		case 2: cur_page = PAGE_ARCADE;  cur_sel = 0; break;
		case 3: cur_page = PAGE_VIDEO;   cur_sel = 0; break;
		case 4: cur_page = PAGE_AUDIO;   cur_sel = 0; break;
		case 5:
			if (fbneofullpad_config_save_global())
				snprintf(status_banner, sizeof(status_banner), "Saved SD:/fbneofullpad.cfg");
			else
				snprintf(status_banner, sizeof(status_banner), "Failed to save config!");
			break;
		case 6: cur_page = PAGE_SYSTEM;  cur_sel = 0; break;
		}
		return;
	}

	if (cur_sel == 2) {
		if (nav == BMFBP_NAV_LEFT)  { coin_player = (coin_player + 3) % 4; return; }
		if (nav == BMFBP_NAV_RIGHT) { coin_player = (coin_player + 1) % 4; return; }
	}
	if (cur_sel == 3 || cur_sel == 4) {
		if (nav == BMFBP_NAV_LEFT)  { bmfbf_cfg.state_slot = (bmfbf_cfg.state_slot + 9) % 10; return; }
		if (nav == BMFBP_NAV_RIGHT) { bmfbf_cfg.state_slot = (bmfbf_cfg.state_slot + 1) % 10; return; }
	}
	if (nav != BMFBP_NAV_ACCEPT) return;

	switch (cur_sel) {
	case 0: fbneofullpad_osd_close(); break;
	case 1: cur_page = PAGE_BROWSER; browser_dirty = 1; break;
	case 2: {
		char msg[32];
		fbneofullpad_input_inject_coin(coin_player);
		fbneofullpad_osd_close();
		snprintf(msg, sizeof(msg), "Coin Inserted (P%d)", coin_player + 1);
		fbneofullpad_show_toast(msg);
		break;
	}
	case 3:
		if (fbneofullpad_save_state(bmfbf_cfg.state_slot))
			snprintf(status_banner, sizeof(status_banner), "Saved state slot %d", bmfbf_cfg.state_slot);
		else
			snprintf(status_banner, sizeof(status_banner), "Save state failed");
		break;
	case 4:
		if (fbneofullpad_load_state(bmfbf_cfg.state_slot)) {
			fbneofullpad_osd_close();
			fbneofullpad_show_toast("State Loaded");
		} else {
			snprintf(status_banner, sizeof(status_banner), "No state in slot %d", bmfbf_cfg.state_slot);
		}
		break;
	case 5:
		fbneofullpad_reset();
		fbneofullpad_osd_close();
		break;
	case 6:  cur_page = PAGE_CONTROLLERS; cur_sel = 0; break;
	case 7:  cur_page = PAGE_ARCADE;      cur_sel = 0; break;
	case 8:  cur_page = PAGE_VIDEO;       cur_sel = 0; break;
	case 9:  cur_page = PAGE_AUDIO;       cur_sel = 0; break;
	case 10:
		if (fbneofullpad_game_config_save())
			snprintf(status_banner, sizeof(status_banner),
			         "Saved configs/%.16s.cfg", fbneofullpad_get_rom_name());
		else
			snprintf(status_banner, sizeof(status_banner), "Failed to save game config!");
		break;
	case 11:
		if (fbneofullpad_game_config_reset())
			snprintf(status_banner, sizeof(status_banner),
			         "Reset %.20s to defaults", fbneofullpad_get_rom_name());
		else
			snprintf(status_banner, sizeof(status_banner), "Failed to reset game config!");
		break;
	case 12:
		if (fbneofullpad_config_save_global())
			snprintf(status_banner, sizeof(status_banner), "Saved SD:/fbneofullpad.cfg");
		else
			snprintf(status_banner, sizeof(status_banner), "Failed to save config!");
		break;
	case 13: cur_page = PAGE_SYSTEM;      cur_sel = 0; break;
	}
}

static void handle_browser_action(enum fbneofullpad_nav nav)
{
	if (browser_dirty)
		scan_directory();
	if (nav == BMFBP_NAV_MENU) {
		if (fbneofullpad_is_loaded()) fbneofullpad_osd_close();
		else { cur_page = PAGE_MAIN; cur_sel = 0; }
		return;
	}
	if (nav == BMFBP_NAV_BACK) {
		navigate_up_dir();
		return;
	}
	if (entry_count == 0 || !entries)
		return;

	if (nav == BMFBP_NAV_UP) {
		cur_sel = (cur_sel + entry_count - 1) % entry_count;
	} else if (nav == BMFBP_NAV_DOWN) {
		cur_sel = (cur_sel + 1) % entry_count;
	} else if (nav == BMFBP_NAV_PGUP || nav == BMFBP_NAV_LEFT) {
		cur_sel -= VISIBLE_ROWS;
		if (cur_sel < 0) cur_sel = 0;
	} else if (nav == BMFBP_NAV_PGDN || nav == BMFBP_NAV_RIGHT) {
		cur_sel += VISIBLE_ROWS;
		if (cur_sel >= entry_count) cur_sel = entry_count - 1;
	} else if (nav == BMFBP_NAV_ACCEPT) {
		const struct dir_entry *e = &entries[cur_sel];
		if (e->is_dir == 2) {
			if (strncmp(e->name, "SD:/", 4) == 0)
				snprintf(browse_dir, sizeof(browse_dir), "%.255s", e->name + 3);
			else
				snprintf(browse_dir, sizeof(browse_dir), "%.255s", e->name);
			browser_dirty = 1;
			return;
		} else if (e->is_dir == 1) {
			if (strcmp(e->name, "..") == 0) {
				navigate_up_dir();
			} else {
				char next[512];
				size_t dl = strlen(browse_dir);
				if (dl > 0 && browse_dir[dl - 1] == '/')
					snprintf(next, sizeof(next), "%.255s%.95s", browse_dir, e->name);
				else
					snprintf(next, sizeof(next), "%.255s/%.95s", browse_dir, e->name);
				snprintf(browse_dir, sizeof(browse_dir), "%.255s", next);
				browser_dirty = 1;
			}
			return;
		} else {
			char full[512];
			size_t dl = strlen(browse_dir);
			if (dl > 0 && browse_dir[dl - 1] == '/')
				snprintf(full, sizeof(full), "%.255s%.95s", browse_dir, e->name);
			else
				snprintf(full, sizeof(full), "%.255s/%.95s", browse_dir, e->name);

			if (fbneofullpad_load_rom(full)) {
				osd_open = 0;
				fbneofullpad_input_flush();
				fbneofullpad_set_osd_mode(0);
			} else {
				snprintf(status_banner, sizeof(status_banner),
				         "Load failed (missing BIOS/parent?)");
			}
			return;
		}
	}

	if (cur_sel < browse_scroll)
		browse_scroll = cur_sel;
	if (cur_sel >= browse_scroll + VISIBLE_ROWS)
		browse_scroll = cur_sel - VISIBLE_ROWS + 1;
}

static void handle_controllers_action(enum fbneofullpad_nav nav)
{
	const int count = 8;
	status_banner[0] = '\0';

	if (nav == BMFBP_NAV_MENU) {
		if (fbneofullpad_is_loaded()) fbneofullpad_osd_close();
		else { cur_page = PAGE_MAIN; cur_sel = 0; }
		return;
	}
	if (nav == BMFBP_NAV_BACK) { cur_page = PAGE_MAIN; cur_sel = 0; return; }
	if (nav == BMFBP_NAV_UP)   { cur_sel = (cur_sel + count - 1) % count; return; }
	if (nav == BMFBP_NAV_DOWN) { cur_sel = (cur_sel + 1) % count; return; }

	int delta = (nav == BMFBP_NAV_LEFT) ? -1
	          : (nav == BMFBP_NAV_RIGHT || nav == BMFBP_NAV_ACCEPT) ? 1 : 0;
	if (!delta) return;

	switch (cur_sel) {
	case 0: /* Port 1 GPIO Mode (Auto / Joystick / Paddles) */
		bmfbf_cfg.joy_mode[0] = (bmfbf_cfg.joy_mode[0] + 3 + delta) % 3;
		fbneofullpad_apply_controller_modes();
		break;
	case 1: /* Port 2 GPIO Mode (Auto / Joystick / Paddles) */
		bmfbf_cfg.joy_mode[1] = (bmfbf_cfg.joy_mode[1] + 3 + delta) % 3;
		fbneofullpad_apply_controller_modes();
		break;
	case 2: /* Paddle Routing (Auto / Mouse/Spinner / Analog Axis) */
		bmfbf_cfg.paddle_route = (bmfbf_cfg.paddle_route + 3 + delta) % 3;
		fbneofullpad_apply_controller_modes();
		break;
	case 3: /* Paddle Sensitivity (Normal 1.0x / Wide 1.35x) */
		bmfbf_cfg.paddle_range = (bmfbf_cfg.paddle_range == BMFBP_PADDLE_RANGE_WIDE)
		                       ? BMFBP_PADDLE_RANGE_NORMAL
		                       : BMFBP_PADDLE_RANGE_WIDE;
		break;
	case 4: /* Invert Paddles */
		bmfbf_cfg.paddle_invert = !bmfbf_cfg.paddle_invert;
		break;
	case 5: /* Swap P1/P2 Ports */
		bmfbf_cfg.swap_ports = !bmfbf_cfg.swap_ports;
		fbneofullpad_apply_controller_modes();
		break;
	case 6: /* GPIO Controllers* (reboot) */
		toggle_host_bool("gpio_joysticks", 1);
		snprintf(status_banner, sizeof(status_banner), "Save Settings + Reboot to apply");
		break;
	case 7: /* Controller & Paddle Test */
		if (nav == BMFBP_NAV_ACCEPT) {
			cur_page = PAGE_CTRL_TEST;
			fbneofullpad_input_flush();
		}
		break;
	}
}

static void handle_arcade_action(enum fbneofullpad_nav nav)
{
	static const int speed_steps[] = { 25, 50, 75, 100, 150, 200 };
	const int n_speeds = (int)(sizeof(speed_steps) / sizeof(speed_steps[0]));
	const int count = 5;
	status_banner[0] = '\0';

	if (nav == BMFBP_NAV_MENU) {
		if (fbneofullpad_is_loaded()) fbneofullpad_osd_close();
		else { cur_page = PAGE_MAIN; cur_sel = 0; }
		return;
	}
	if (nav == BMFBP_NAV_BACK) { cur_page = PAGE_MAIN; cur_sel = 0; return; }
	if (nav == BMFBP_NAV_UP)   { cur_sel = (cur_sel + count - 1) % count; return; }
	if (nav == BMFBP_NAV_DOWN) { cur_sel = (cur_sel + 1) % count; return; }

	int delta = (nav == BMFBP_NAV_LEFT) ? -1
	          : (nav == BMFBP_NAV_RIGHT || nav == BMFBP_NAV_ACCEPT) ? 1 : 0;
	if (!delta) return;

	switch (cur_sel) {
	case 0:
		bmfbf_cfg.tate_mode = (bmfbf_cfg.tate_mode + 3 + delta) % 3;
		fbneofullpad_mark_options_dirty();
		break;
	case 1:
		bmfbf_cfg.neogeo_mode = (bmfbf_cfg.neogeo_mode + 3 + delta) % 3;
		fbneofullpad_mark_options_dirty();
		snprintf(status_banner, sizeof(status_banner), "Neo Geo mode applies on reload/reset");
		break;
	case 2: {
		int idx = 3;
		for (int i = 0; i < n_speeds; i++) {
			if (speed_steps[i] == bmfbf_cfg.analog_speed) { idx = i; break; }
		}
		idx = (idx + n_speeds + delta) % n_speeds;
		bmfbf_cfg.analog_speed = speed_steps[idx];
		fbneofullpad_mark_options_dirty();
		break;
	}
	case 3:
		bmfbf_cfg.diag_input = !bmfbf_cfg.diag_input;
		fbneofullpad_mark_options_dirty();
		break;
	case 4:
		if (nav == BMFBP_NAV_ACCEPT) { cur_page = PAGE_MAIN; cur_sel = 0; }
		break;
	}
}

static void handle_video_action(enum fbneofullpad_nav nav)
{
	static const char *const vsync_vals[3] = { "auto", "on", "off" };
	static const char *const res_vals[3]   = { "auto", "1280x720", "1920x1080" };
	int has_res = host_display_resolution_choice();
	int count = has_res ? 7 : 6;
	status_banner[0] = '\0';

	if (nav == BMFBP_NAV_MENU) {
		if (fbneofullpad_is_loaded()) fbneofullpad_osd_close();
		else { cur_page = PAGE_MAIN; cur_sel = 0; }
		return;
	}
	if (nav == BMFBP_NAV_BACK) { cur_page = PAGE_MAIN; cur_sel = 0; return; }
	if (nav == BMFBP_NAV_UP)   { cur_sel = (cur_sel + count - 1) % count; return; }
	if (nav == BMFBP_NAV_DOWN) { cur_sel = (cur_sel + 1) % count; return; }

	if (cur_sel == 0) {
		if (nav == BMFBP_NAV_LEFT) {
			if (bmfbf_cfg.screen_scale > BMFBP_SCREEN_SCALE_MIN)
				bmfbf_cfg.screen_scale--;
		} else if (nav == BMFBP_NAV_RIGHT) {
			if (bmfbf_cfg.screen_scale < BMFBP_SCREEN_SCALE_MAX)
				bmfbf_cfg.screen_scale++;
		} else if (nav == BMFBP_NAV_ACCEPT) {
			bmfbf_cfg.screen_scale = BMFBP_SCREEN_SCALE_DEF;
		} else {
			return;
		}
		fbneofullpad_apply_video_scale();
		if (fbneofullpad_is_loaded())
			snprintf(status_banner, sizeof(status_banner), "Live! Save Game or Global in Main");
		else
			snprintf(status_banner, sizeof(status_banner), "Live! Save Settings in Main");
		return;
	}

	int delta = (nav == BMFBP_NAV_LEFT) ? -1
	          : (nav == BMFBP_NAV_RIGHT || nav == BMFBP_NAV_ACCEPT) ? 1 : 0;
	if (!delta) return;

	if (cur_sel == 1)      toggle_host_bool("crt_shader", 0);
	else if (cur_sel == 2) toggle_host_bool("smooth", 0);
	else if (cur_sel == 3) toggle_host_bool("crt_curvature", 0);
	else if (cur_sel == 4) cycle_option("vsync", "auto", vsync_vals, 3, delta);
	else if (has_res && cur_sel == 5) cycle_option("resolution", "auto", res_vals, 3, delta);
	else if (nav == BMFBP_NAV_ACCEPT) { cur_page = PAGE_MAIN; cur_sel = 0; return; }
	snprintf(status_banner, sizeof(status_banner), "Save Settings + Reboot to apply");
}

static void handle_audio_action(enum fbneofullpad_nav nav)
{
	static const char *const aud_vals[3] = { "auto", "hdmi", "analog" };
	const int count = 3;
	status_banner[0] = '\0';

	if (nav == BMFBP_NAV_MENU) {
		if (fbneofullpad_is_loaded()) fbneofullpad_osd_close();
		else { cur_page = PAGE_MAIN; cur_sel = 0; }
		return;
	}
	if (nav == BMFBP_NAV_BACK) { cur_page = PAGE_MAIN; cur_sel = 0; return; }
	if (nav == BMFBP_NAV_UP)   { cur_sel = (cur_sel + count - 1) % count; return; }
	if (nav == BMFBP_NAV_DOWN) { cur_sel = (cur_sel + 1) % count; return; }

	int delta = (nav == BMFBP_NAV_LEFT) ? -1
	          : (nav == BMFBP_NAV_RIGHT || nav == BMFBP_NAV_ACCEPT) ? 1 : 0;
	if (!delta) return;

	if (cur_sel == 0) {
		int vol = host_option_int("volume", 100);
		vol += (delta < 0) ? -10 : 10;
		if (vol < 0) vol = 0;
		if (vol > 100) vol = 100;
		char buf[16];
		snprintf(buf, sizeof(buf), "%d", vol);
		host_option_set("volume", buf);
		snprintf(status_banner, sizeof(status_banner), "Save Settings + Reboot (%d%%)", vol);
	} else if (cur_sel == 1) {
		cycle_option("audio_out", "auto", aud_vals, 3, delta);
		snprintf(status_banner, sizeof(status_banner), "Save Settings + Reboot to apply");
	} else if (cur_sel == 2 && nav == BMFBP_NAV_ACCEPT) {
		cur_page = PAGE_MAIN;
		cur_sel = 0;
	}
}

static void handle_system_action(enum fbneofullpad_nav nav)
{
	const int count = 5;
	status_banner[0] = '\0';

	if (nav == BMFBP_NAV_MENU) {
		if (fbneofullpad_is_loaded()) fbneofullpad_osd_close();
		else { cur_page = PAGE_MAIN; cur_sel = 0; }
		return;
	}
	if (nav == BMFBP_NAV_BACK) { cur_page = PAGE_MAIN; cur_sel = 0; return; }
	if (nav == BMFBP_NAV_UP)   { cur_sel = (cur_sel + count - 1) % count; return; }
	if (nav == BMFBP_NAV_DOWN) { cur_sel = (cur_sel + 1) % count; return; }

	if (cur_sel == 0 && (nav == BMFBP_NAV_LEFT || nav == BMFBP_NAV_RIGHT || nav == BMFBP_NAV_ACCEPT)) {
		int dir = (nav == BMFBP_NAV_LEFT) ? 2 : 1;
		int dst = (host_log_destination() + dir) % 3;
		host_set_log_destination(dst);
		static const char *const names[3] = { "off", "uart", "file" };
		host_option_set("enable_logging", names[dst]);
		return;
	}
	if (nav != BMFBP_NAV_ACCEPT) return;

	switch (cur_sel) {
	case 1:
		if (fbneofullpad_config_save_global())
			snprintf(status_banner, sizeof(status_banner), "Saved SD:/fbneofullpad.cfg");
		else
			snprintf(status_banner, sizeof(status_banner), "Failed to save config!");
		break;
	case 2:
		fbneofullpad_config_save();
		host_reboot();
		break;
	case 3:
		fbneofullpad_config_save();
		host_power_off();
		break;
	case 4:
		cur_page = PAGE_MAIN;
		cur_sel = 0;
		break;
	}
}

void fbneofullpad_osd_handle_nav(enum fbneofullpad_nav nav)
{
	if (!osd_open || nav == BMFBP_NAV_NONE)
		return;

	if (cur_page == PAGE_CTRL_TEST) {
		if (nav == BMFBP_NAV_BACK || nav == BMFBP_NAV_MENU) {
			cur_page = PAGE_CONTROLLERS;
			cur_sel = 7;
			fbneofullpad_input_flush();
		}
		return;
	}

	switch (cur_page) {
	case PAGE_MAIN:        handle_main_action(nav); break;
	case PAGE_BROWSER:     handle_browser_action(nav); break;
	case PAGE_CONTROLLERS: handle_controllers_action(nav); break;
	case PAGE_ARCADE:      handle_arcade_action(nav); break;
	case PAGE_VIDEO:       handle_video_action(nav); break;
	case PAGE_AUDIO:       handle_audio_action(nav); break;
	case PAGE_SYSTEM:      handle_system_action(nav); break;
	default: break;
	}
}

/* ---- Rendering ---------------------------------------------------------- */

static void draw_menu_row(uint16_t *fb, int pitch, int y,
                          const char *label, const char *val, int selected)
{
	if (selected)
		fill_rect(fb, pitch, FBNEOFULLPAD_OSD_W, FBNEOFULLPAD_OSD_H, 12, y - 2, 296, 12, COL_SELECT);
	uint16_t fg = selected ? COL_TEXT_SEL : COL_TEXT;
	uint16_t vfg = selected ? COL_TEXT_SEL : COL_ACCENT;
	draw_text(fb, pitch, FBNEOFULLPAD_OSD_W, FBNEOFULLPAD_OSD_H, 16, y, label, fg, 22);
	if (val && *val) {
		int vlen = (int)strlen(val);
		if (vlen > 15) vlen = 15;
		draw_text(fb, pitch, FBNEOFULLPAD_OSD_W, FBNEOFULLPAD_OSD_H, 304 - vlen * 8, y, val, vfg, vlen);
	}
}

static void format_usb_pad_brief(int pad, char *out, size_t size)
{
	int st = host_pad_state(pad);
	if (st < 0) {
		snprintf(out, size, "None");
		return;
	}
	char act[12] = "";
	int n = 0;
	if (st & HOST_PAD_UP)    act[n++] = 'U';
	if (st & HOST_PAD_DOWN)  act[n++] = 'D';
	if (st & HOST_PAD_LEFT)  act[n++] = 'L';
	if (st & HOST_PAD_RIGHT) act[n++] = 'R';
	if (st & HOST_PAD_A)     act[n++] = 'A';
	if (st & HOST_PAD_B)     act[n++] = 'B';
	if (st & HOST_PAD_X)     act[n++] = 'X';
	if (st & HOST_PAD_Y)     act[n++] = 'Y';
	if (st & HOST_PAD_START) act[n++] = 'S';
	act[n] = '\0';
	if (n > 0)
		snprintf(out, size, "OK(%s)", act);
	else
		snprintf(out, size, "Ready");
}

void fbneofullpad_osd_render(uint16_t *fb, int pitch_pixels)
{
	if (!osd_open)
		return;
	if (cur_page == PAGE_BROWSER && browser_dirty)
		scan_directory();

	char buf[80];

	/* Background & Header */
	fill_rect(fb, pitch_pixels, FBNEOFULLPAD_OSD_W, FBNEOFULLPAD_OSD_H, 0, 0, FBNEOFULLPAD_OSD_W, FBNEOFULLPAD_OSD_H, COL_BG);
	fill_rect(fb, pitch_pixels, FBNEOFULLPAD_OSD_W, FBNEOFULLPAD_OSD_H, 0, 0, FBNEOFULLPAD_OSD_W, 20, COL_HEADER);

	const char *title = "FBNeoFullPad - Full FBNeo + Paddles";
	if (cur_page == PAGE_BROWSER)          title = "FBNeoFullPad - ROM / ISO Browser";
	else if (cur_page == PAGE_CONTROLLERS) title = "CONTROLLERS & GPIO PADDLES";
	else if (cur_page == PAGE_CTRL_TEST)   title = "LIVE CONTROLLER & 4-PADDLE TEST";
	else if (cur_page == PAGE_ARCADE)      title = "FBNEO CORE OPTIONS";
#if defined(RASPPI) && RASPPI == 4
	else if (cur_page == PAGE_VIDEO)       title = "VIDEO & CRT (PI 4)";
#else
	else if (cur_page == PAGE_VIDEO)       title = "VIDEO & CRT (PI 5)";
#endif
	else if (cur_page == PAGE_AUDIO)       title = "AUDIO SETTINGS";
	else if (cur_page == PAGE_SYSTEM)      title = "SYSTEM & ABOUT";

	draw_text(fb, pitch_pixels, FBNEOFULLPAD_OSD_W, FBNEOFULLPAD_OSD_H, 8, 6, title, COL_TEXT, 38);

	/* Inner frame */
	fill_rect(fb, pitch_pixels, FBNEOFULLPAD_OSD_W, FBNEOFULLPAD_OSD_H, 8, 24, 304, 186, COL_PANEL);

	const char *hint = "A/Enter:OK  B/Esc:Back  L/R:Change";

	if (cur_page == PAGE_MAIN) {
		int loaded = fbneofullpad_is_loaded();
		if (!loaded) {
			int y = 32;
			draw_menu_row(fb, pitch_pixels, y +  0, "Load ROM / ISO...", "/fbneofullpad", cur_sel == 0);
			draw_menu_row(fb, pitch_pixels, y + 14, "Controllers & Paddles", ">", cur_sel == 1);
			draw_menu_row(fb, pitch_pixels, y + 28, "Core Options", ">", cur_sel == 2);
			draw_menu_row(fb, pitch_pixels, y + 42, "Video & CRT", ">", cur_sel == 3);
			draw_menu_row(fb, pitch_pixels, y + 56, "Audio Settings", ">", cur_sel == 4);
			draw_menu_row(fb, pitch_pixels, y + 70, "Save Settings", "", cur_sel == 5);
			draw_menu_row(fb, pitch_pixels, y + 84, "System / Reboot / Power", ">", cur_sel == 6);

			char m1[20], m2[20];
			format_gpio_mode_label(0, m1, sizeof(m1));
			format_gpio_mode_label(1, m2, sizeof(m2));
			snprintf(buf, sizeof(buf), "J1:%s  J2:%s", m1, m2);
			draw_text(fb, pitch_pixels, FBNEOFULLPAD_OSD_W, FBNEOFULLPAD_OSD_H, 14, 140, buf, COL_OK, 36);
			draw_text(fb, pitch_pixels, FBNEOFULLPAD_OSD_W, FBNEOFULLPAD_OSD_H, 14, 154,
			          "ROMs: /fbneofullpad/roms (.zip .7z)", COL_DIM, 36);
			draw_text(fb, pitch_pixels, FBNEOFULLPAD_OSD_W, FBNEOFULLPAD_OSD_H, 14, 166,
			          "BIOS: /fbneofullpad/bios", COL_DIM, 36);
			draw_text(fb, pitch_pixels, FBNEOFULLPAD_OSD_W, FBNEOFULLPAD_OSD_H, 14, 180,
			          "USB Pads + Dual DE-9 + 4 Paddles", COL_ACCENT, 36);
			draw_text(fb, pitch_pixels, FBNEOFULLPAD_OSD_W, FBNEOFULLPAD_OSD_H, 14, 193,
			          "OSD: F1/Esc or Home / Sel+Start", COL_DIM, 36);
		} else {
			char slot_s[16], coin_s[16];
			snprintf(slot_s, sizeof(slot_s), "< Slot %d >", bmfbf_cfg.state_slot);
			snprintf(coin_s, sizeof(coin_s), "< P%d >", coin_player + 1);
			const char *gcfg_lbl = fbneofullpad_game_config_is_active() ? "Custom" : "Default";
			int y = 27;
			draw_menu_row(fb, pitch_pixels, y +   0, "Resume Game", "", cur_sel == 0);
			draw_menu_row(fb, pitch_pixels, y +  13, "Load ROM / ISO...", ">", cur_sel == 1);
			draw_menu_row(fb, pitch_pixels, y +  26, "Insert Coin", coin_s, cur_sel == 2);
			draw_menu_row(fb, pitch_pixels, y +  39, "Save State", slot_s, cur_sel == 3);
			draw_menu_row(fb, pitch_pixels, y +  52, "Load State", slot_s, cur_sel == 4);
			draw_menu_row(fb, pitch_pixels, y +  65, "Reset Game", "", cur_sel == 5);
			draw_menu_row(fb, pitch_pixels, y +  78, "Controllers & Paddles", ">", cur_sel == 6);
			draw_menu_row(fb, pitch_pixels, y +  91, "Core Options", ">", cur_sel == 7);
			draw_menu_row(fb, pitch_pixels, y + 104, "Video & CRT", ">", cur_sel == 8);
			draw_menu_row(fb, pitch_pixels, y + 117, "Audio Settings", ">", cur_sel == 9);
			draw_menu_row(fb, pitch_pixels, y + 130, "Save Game Settings", gcfg_lbl, cur_sel == 10);
			draw_menu_row(fb, pitch_pixels, y + 143, "Reset Game Settings", "", cur_sel == 11);
			draw_menu_row(fb, pitch_pixels, y + 156, "Save Global Settings", "", cur_sel == 12);
			draw_menu_row(fb, pitch_pixels, y + 169, "System / Reboot / Power", ">", cur_sel == 13);
		}
	} else if (cur_page == PAGE_BROWSER) {
		const char *dlabel = (strcmp(browse_dir, "__VOLUMES__") == 0) ? "Select Drive:" : browse_dir;
		draw_text(fb, pitch_pixels, FBNEOFULLPAD_OSD_W, FBNEOFULLPAD_OSD_H, 14, 27, dlabel, COL_ACCENT, 36);
		if (entry_count == 0 || !entries) {
			draw_text(fb, pitch_pixels, FBNEOFULLPAD_OSD_W, FBNEOFULLPAD_OSD_H, 16, 54,
			          "No .zip/.7z/.chd/.cue ROMs found.", COL_DIM, 34);
		} else {
			for (int i = 0; i < VISIBLE_ROWS && (browse_scroll + i) < entry_count; i++) {
				int idx = browse_scroll + i;
				int y = 40 + i * 10;
				int sel = (idx == cur_sel);
				if (sel)
					fill_rect(fb, pitch_pixels, FBNEOFULLPAD_OSD_W, FBNEOFULLPAD_OSD_H, 12, y - 1, 296, 10, COL_SELECT);
				char line[48];
				if (entries[idx].is_dir)
					snprintf(line, sizeof(line), "[%.34s]", entries[idx].name);
				else
					snprintf(line, sizeof(line), "%.36s", entries[idx].name);
				draw_text(fb, pitch_pixels, FBNEOFULLPAD_OSD_W, FBNEOFULLPAD_OSD_H, 16, y,
				          line, sel ? COL_TEXT_SEL : (entries[idx].is_dir ? COL_ACCENT : COL_TEXT), 36);
			}
		}
		hint = "A/Enter:Load  B/Bksp:Up  L/R:Page";
	} else if (cur_page == PAGE_CONTROLLERS) {
		char m1[24], m2[24];
		format_gpio_mode_label(0, m1, sizeof(m1));
		format_gpio_mode_label(1, m2, sizeof(m2));
		int y = 30;
		draw_menu_row(fb, pitch_pixels, y +  0, "Port 1 GPIO Mode", m1, cur_sel == 0);
		draw_menu_row(fb, pitch_pixels, y + 14, "Port 2 GPIO Mode", m2, cur_sel == 1);
		draw_menu_row(fb, pitch_pixels, y + 28, "Paddle Routing",   paddle_route_label(bmfbf_cfg.paddle_route), cur_sel == 2);
		draw_menu_row(fb, pitch_pixels, y + 42, "Paddle Sensitivity", paddle_range_label(bmfbf_cfg.paddle_range), cur_sel == 3);
		draw_menu_row(fb, pitch_pixels, y + 56, "Invert Paddles",   bmfbf_cfg.paddle_invert ? "On" : "Off", cur_sel == 4);
		draw_menu_row(fb, pitch_pixels, y + 70, "Swap P1/P2 Ports", bmfbf_cfg.swap_ports ? "On" : "Off", cur_sel == 5);
		draw_menu_row(fb, pitch_pixels, y + 84, "GPIO Controllers*", option_bool("gpio_joysticks", 1) ? "On" : "Off", cur_sel == 6);
		draw_menu_row(fb, pitch_pixels, y + 98, "Controller & Paddle Test", ">", cur_sel == 7);

		snprintf(buf, sizeof(buf), "FBNeo P1:%-10.10s P2:%-10.10s",
		         fbneofullpad_port_device_desc(0), fbneofullpad_port_device_desc(1));
		draw_text(fb, pitch_pixels, FBNEOFULLPAD_OSD_W, FBNEOFULLPAD_OSD_H, 14, 148, buf, COL_ACCENT, 36);

		snprintf(buf, sizeof(buf), "USB: P1:%s P2:%s P3:%s P4:%s",
		         host_pad_state(0) >= 0 ? "OK" : "--",
		         host_pad_state(1) >= 0 ? "OK" : "--",
		         host_pad_state(2) >= 0 ? "OK" : "--",
		         host_pad_state(3) >= 0 ? "OK" : "--");
		draw_text(fb, pitch_pixels, FBNEOFULLPAD_OSD_W, FBNEOFULLPAD_OSD_H, 14, 162, buf, COL_OK, 36);

		if (fbneofullpad_is_loaded()) {
			if (fbneofullpad_game_config_is_active()) {
				snprintf(buf, sizeof(buf), "Game Cfg: configs/%.12s.cfg", fbneofullpad_get_rom_name());
				draw_text(fb, pitch_pixels, FBNEOFULLPAD_OSD_W, FBNEOFULLPAD_OSD_H, 14, 176, buf, COL_OK, 36);
			} else {
				draw_text(fb, pitch_pixels, FBNEOFULLPAD_OSD_W, FBNEOFULLPAD_OSD_H, 14, 176,
				          "Game Cfg: Defaults (Save in Main)", COL_DIM, 36);
			}
		} else {
			draw_text(fb, pitch_pixels, FBNEOFULLPAD_OSD_W, FBNEOFULLPAD_OSD_H, 14, 176,
			          "DE-9 J1/J2: Auto switches Joy/Paddles", COL_DIM, 36);
		}
#if defined(RASPPI) && RASPPI == 4
		draw_text(fb, pitch_pixels, FBNEOFULLPAD_OSD_W, FBNEOFULLPAD_OSD_H, 14, 189,
		          "RP2040-Zero UART4 (GPIO 9, 921600)", COL_DIM, 36);
#else
		draw_text(fb, pitch_pixels, FBNEOFULLPAD_OSD_W, FBNEOFULLPAD_OSD_H, 14, 189,
		          "RP2040-Zero UART3 (GPIO 9, 921600)", COL_DIM, 36);
#endif
		hint = "Left/Right:Change  *Needs Reboot";
	} else if (cur_page == PAGE_CTRL_TEST) {
		for (int port = 0; port < 2; port++) {
			int base_y = 28 + port * 64;
			int gpio = host_gpio_joystick(port);
			int p0 = host_gpio_paddle(port, 0);
			int p1 = host_gpio_paddle(port, 1);
			int is_pad = fbneofullpad_gpio_port_paddles(port);
			char mode_lbl[24];
			format_gpio_mode_label(port, mode_lbl, sizeof(mode_lbl));

			snprintf(buf, sizeof(buf), "DE-9 Port %d (J%d): %s", port + 1, port + 1, mode_lbl);
			draw_text(fb, pitch_pixels, FBNEOFULLPAD_OSD_W, FBNEOFULLPAD_OSD_H, 14, base_y, buf,
			          is_pad ? COL_OK : COL_ACCENT, 36);

			snprintf(buf, sizeof(buf), "Joy: %s %s %s %s %s %s",
			         (gpio & HOST_JOY_UP)    ? "UP" : "--",
			         (gpio & HOST_JOY_DOWN)  ? "DN" : "--",
			         (gpio & HOST_JOY_LEFT)  ? "LT" : "--",
			         (gpio & HOST_JOY_RIGHT) ? "RT" : "--",
			         (gpio & HOST_JOY_FIRE)  ? "F1" : "--",
			         (gpio & HOST_JOY_FIRE2) ? "F2" : "--");
			draw_text(fb, pitch_pixels, FBNEOFULLPAD_OSD_W, FBNEOFULLPAD_OSD_H, 14, base_y + 12, buf, COL_TEXT, 36);

			char s0[8], s1[8];
			if (p0 >= 0) snprintf(s0, sizeof(s0), "%3d", p0 > 228 ? 228 : p0); else strcpy(s0, "---");
			if (p1 >= 0) snprintf(s1, sizeof(s1), "%3d", p1 > 228 ? 228 : p1); else strcpy(s1, "---");

			snprintf(buf, sizeof(buf), "POT%d:%s P%dB:%s",
			         port * 2, s0, port * 2 + 1, (gpio & HOST_JOY_LEFT) ? "ON " : "off");
			draw_text(fb, pitch_pixels, FBNEOFULLPAD_OSD_W, FBNEOFULLPAD_OSD_H, 14, base_y + 25, buf, COL_DIM, 20);
			draw_pot_bar(fb, pitch_pixels, 174, base_y + 25, 130, p0);

			snprintf(buf, sizeof(buf), "POT%d:%s P%dB:%s",
			         port * 2 + 1, s1, port * 2 + 2, (gpio & HOST_JOY_RIGHT) ? "ON " : "off");
			draw_text(fb, pitch_pixels, FBNEOFULLPAD_OSD_W, FBNEOFULLPAD_OSD_H, 14, base_y + 38, buf, COL_DIM, 20);
			draw_pot_bar(fb, pitch_pixels, 174, base_y + 38, 130, p1);
		}

		char u0[16], u1[16], u2[16], u3[16];
		format_usb_pad_brief(0, u0, sizeof(u0));
		format_usb_pad_brief(1, u1, sizeof(u1));
		format_usb_pad_brief(2, u2, sizeof(u2));
		format_usb_pad_brief(3, u3, sizeof(u3));
		snprintf(buf, sizeof(buf), "USB P1:%-10.10s P2:%-10.10s", u0, u1);
		draw_text(fb, pitch_pixels, FBNEOFULLPAD_OSD_W, FBNEOFULLPAD_OSD_H, 14, 158, buf, COL_TEXT, 36);
		snprintf(buf, sizeof(buf), "USB P3:%-10.10s P4:%-10.10s", u2, u3);
		draw_text(fb, pitch_pixels, FBNEOFULLPAD_OSD_W, FBNEOFULLPAD_OSD_H, 14, 170, buf, COL_TEXT, 36);

		const char *bridge = "Idle / Not Connected";
		if (fbneofullpad_gpio_paddle_present(0) || fbneofullpad_gpio_paddle_present(1))
			bridge = "Paddles Detected";
		else if (host_gpio_paddles_online())
			bridge = "RP2040 Online (No Paddles)";
#if defined(RASPPI) && RASPPI == 4
		snprintf(buf, sizeof(buf), "UART4: %s", bridge);
#else
		snprintf(buf, sizeof(buf), "UART3: %s", bridge);
#endif
		draw_text(fb, pitch_pixels, FBNEOFULLPAD_OSD_W, FBNEOFULLPAD_OSD_H, 14, 184, buf, COL_OK, 36);

		snprintf(buf, sizeof(buf), "Swap:%s  Route:%s",
		         bmfbf_cfg.swap_ports ? "On" : "Off",
		         paddle_route_label(bmfbf_cfg.paddle_route));
		draw_text(fb, pitch_pixels, FBNEOFULLPAD_OSD_W, FBNEOFULLPAD_OSD_H, 14, 196, buf, COL_DIM, 36);
		hint = "Esc / Bksp / Pad B: Back";
	} else if (cur_page == PAGE_ARCADE) {
		static const char *const tate_names[3] = { "Normal TV", "TATE 90 CW", "TATE 90 CCW" };
		static const char *const neo_names[3]  = { "MVS Arcade", "AES Console", "UniBIOS" };
		char spd_s[16];
		snprintf(spd_s, sizeof(spd_s), "%d%%", bmfbf_cfg.analog_speed);
		int y = 34;
		draw_menu_row(fb, pitch_pixels, y +  0, "Vertical Display", tate_names[bmfbf_cfg.tate_mode % 3], cur_sel == 0);
		draw_menu_row(fb, pitch_pixels, y + 14, "Neo Geo Mode",     neo_names[bmfbf_cfg.neogeo_mode % 3], cur_sel == 1);
		draw_menu_row(fb, pitch_pixels, y + 28, "Analog Speed",     spd_s, cur_sel == 2);
		draw_menu_row(fb, pitch_pixels, y + 42, "Hold Start Diag",  bmfbf_cfg.diag_input ? "On" : "Off", cur_sel == 3);
		draw_menu_row(fb, pitch_pixels, y + 56, "Back",             "", cur_sel == 4);

		draw_text(fb, pitch_pixels, FBNEOFULLPAD_OSD_W, FBNEOFULLPAD_OSD_H, 14, 134,
		          "Analog Speed tunes FBNeo's internal", COL_DIM, 36);
		draw_text(fb, pitch_pixels, FBNEOFULLPAD_OSD_W, FBNEOFULLPAD_OSD_H, 14, 146,
		          "spinner / dial / steering scaling.", COL_DIM, 36);
		if (fbneofullpad_is_loaded()) {
			if (fbneofullpad_game_config_is_active()) {
				snprintf(buf, sizeof(buf), "Game Cfg: configs/%.12s.cfg", fbneofullpad_get_rom_name());
				draw_text(fb, pitch_pixels, FBNEOFULLPAD_OSD_W, FBNEOFULLPAD_OSD_H, 14, 166, buf, COL_OK, 36);
			} else {
				draw_text(fb, pitch_pixels, FBNEOFULLPAD_OSD_W, FBNEOFULLPAD_OSD_H, 14, 166,
				          "Game Cfg: Defaults (Save in Main)", COL_DIM, 36);
			}
		}
	} else if (cur_page == PAGE_VIDEO) {
		int has_res = host_display_resolution_choice();
		char scale_s[20];
		if (bmfbf_cfg.screen_scale >= BMFBP_SCREEN_SCALE_MAX)
			snprintf(scale_s, sizeof(scale_s), "100%% (Full)");
		else
			snprintf(scale_s, sizeof(scale_s), "%d%% (-%d%%)",
			         bmfbf_cfg.screen_scale, 100 - bmfbf_cfg.screen_scale);
		int y = 30;
		draw_menu_row(fb, pitch_pixels, y +  0, "Screen Scale",   scale_s, cur_sel == 0);
		draw_menu_row(fb, pitch_pixels, y + 14, "CRT Shader*",    option_bool("crt_shader", 0) ? "On" : "Off", cur_sel == 1);
		draw_menu_row(fb, pitch_pixels, y + 28, "Smooth Filter*", option_bool("smooth", 0) ? "On" : "Off", cur_sel == 2);
		draw_menu_row(fb, pitch_pixels, y + 42, "CRT Curvature*", option_bool("crt_curvature", 0) ? "On" : "Off", cur_sel == 3);
		draw_menu_row(fb, pitch_pixels, y + 56, "VSync Lock*",    host_option("vsync", "auto"), cur_sel == 4);
		if (has_res) {
			draw_menu_row(fb, pitch_pixels, y + 70, "Pi 5 Resolution*", host_option("resolution", "auto"), cur_sel == 5);
			draw_menu_row(fb, pitch_pixels, y + 84, "Back", "", cur_sel == 6);
		} else {
			draw_menu_row(fb, pitch_pixels, y + 70, "Back", "", cur_sel == 5);
		}
		draw_text(fb, pitch_pixels, FBNEOFULLPAD_OSD_W, FBNEOFULLPAD_OSD_H, 14, 138,
		          "Screen Scale is live (no reboot)", COL_DIM, 36);
		draw_text(fb, pitch_pixels, FBNEOFULLPAD_OSD_W, FBNEOFULLPAD_OSD_H, 14, 150,
		          "Lower below 100% for TV overscan", COL_DIM, 36);
		if (fbneofullpad_is_loaded()) {
			if (fbneofullpad_game_config_is_active()) {
				snprintf(buf, sizeof(buf), "Game Cfg: configs/%.12s.cfg", fbneofullpad_get_rom_name());
				draw_text(fb, pitch_pixels, FBNEOFULLPAD_OSD_W, FBNEOFULLPAD_OSD_H, 14, 168, buf, COL_OK, 36);
			} else {
				draw_text(fb, pitch_pixels, FBNEOFULLPAD_OSD_W, FBNEOFULLPAD_OSD_H, 14, 168,
				          "Game Cfg: Defaults (Save in Main)", COL_DIM, 36);
			}
		}
		hint = "L/R:Change  A:100%  *Needs Reboot";
	} else if (cur_page == PAGE_AUDIO) {
		char vol_s[16];
		snprintf(vol_s, sizeof(vol_s), "%d%%", host_option_int("volume", 100));
		int y = 34;
		draw_menu_row(fb, pitch_pixels, y +  0, "Volume*",       vol_s, cur_sel == 0);
		draw_menu_row(fb, pitch_pixels, y + 14, "Audio Output*", host_option("audio_out", "auto"), cur_sel == 1);
		draw_menu_row(fb, pitch_pixels, y + 28, "Back",          "", cur_sel == 2);
		draw_text(fb, pitch_pixels, FBNEOFULLPAD_OSD_W, FBNEOFULLPAD_OSD_H, 14, 108,
		          "HDMI Audio: 48 kHz DC-blocked DRC", COL_DIM, 36);
		draw_text(fb, pitch_pixels, FBNEOFULLPAD_OSD_W, FBNEOFULLPAD_OSD_H, 14, 124,
		          "Keys: 5-8=Coin P1-4  1-4=Start P1-4", COL_DIM, 36);
		draw_text(fb, pitch_pixels, FBNEOFULLPAD_OSD_W, FBNEOFULLPAD_OSD_H, 14, 138,
		          "      F2=Diag F3=Reset F7/F8=State", COL_DIM, 36);
		hint = "Left/Right:Change  *Needs Reboot";
	} else if (cur_page == PAGE_SYSTEM) {
		static const char *const log_names[3] = { "Off", "UART", "File" };
		int dst = host_log_destination();
		if (dst < 0 || dst > 2) dst = 0;
		int y = 34;
		draw_menu_row(fb, pitch_pixels, y +  0, "Logging",                  log_names[dst], cur_sel == 0);
		draw_menu_row(fb, pitch_pixels, y + 14, "Save Global Settings",     "", cur_sel == 1);
		draw_menu_row(fb, pitch_pixels, y + 28, "Reboot to Boot Menu",      "", cur_sel == 2);
		draw_menu_row(fb, pitch_pixels, y + 42, "Shut Down Raspberry Pi",   "", cur_sel == 3);
		draw_menu_row(fb, pitch_pixels, y + 56, "Back",                     "", cur_sel == 4);

		draw_text(fb, pitch_pixels, FBNEOFULLPAD_OSD_W, FBNEOFULLPAD_OSD_H, 14, 130,
		          "FBNeoFullPad v" FBNEOFULLPAD_VERSION " (" FBNEOFULLPAD_GIT ")", COL_ACCENT, 36);
		draw_text(fb, pitch_pixels, FBNEOFULLPAD_OSD_W, FBNEOFULLPAD_OSD_H, 14, 144,
		          "Full FinalBurn Neo (All Systems)", COL_DIM, 36);
		draw_text(fb, pitch_pixels, FBNEOFULLPAD_OSD_W, FBNEOFULLPAD_OSD_H, 14, 158,
		          "BM800Pad Dual DE-9 + 4-Paddle RP2040", COL_DIM, 36);
		draw_text(fb, pitch_pixels, FBNEOFULLPAD_OSD_W, FBNEOFULLPAD_OSD_H, 14, 172,
		          host_model_name(), COL_DIM, 36);
	}

	/* Footer / Status */
	fill_rect(fb, pitch_pixels, FBNEOFULLPAD_OSD_W, FBNEOFULLPAD_OSD_H, 0, 214, FBNEOFULLPAD_OSD_W, 26, COL_BLACK);
	if (status_banner[0]) {
		draw_text(fb, pitch_pixels, FBNEOFULLPAD_OSD_W, FBNEOFULLPAD_OSD_H, 8, 218, status_banner, COL_SELECT, 38);
	} else {
		char st[64];
		fbneofullpad_get_status(st, sizeof(st));
		draw_text(fb, pitch_pixels, FBNEOFULLPAD_OSD_W, FBNEOFULLPAD_OSD_H, 8, 218, st, COL_DIM, 38);
	}
	draw_text(fb, pitch_pixels, FBNEOFULLPAD_OSD_W, FBNEOFULLPAD_OSD_H, 8, 229, hint, COL_DIM, 38);
}

void fbneofullpad_osd_frame(uint16_t *fb, int pitch_pixels)
{
	enum fbneofullpad_nav nav = fbneofullpad_input_poll_nav(fbneofullpad_osd_is_test_mode());
	if (nav != BMFBP_NAV_NONE)
		fbneofullpad_osd_handle_nav(nav);

	if (osd_open)
		fbneofullpad_osd_render(fb, pitch_pixels);
}
