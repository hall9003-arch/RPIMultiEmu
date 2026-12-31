/*
 * osd.cpp - on-screen menu, ROM browser, and live Controller/Paddle Test for BM2600Pad.
 *
 * BM2600Pad - Bare-metal Atari 2600 emulator with GPIO joysticks & 4 paddles
 * for Raspberry Pi 4 & 5 in RPIMultiEmu.
 * Copyright (C) 2026 hall9003-arch <https://github.com/hall9003-arch/RPIMultiEmu>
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

#include "osd.h"
#include "bm2600.h"
#include "input.h"
#include "../host.h"

#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#ifndef BM2600PAD_VERSION
#ifdef RPIMULTIEMU_VERSION
#define BM2600PAD_VERSION RPIMULTIEMU_VERSION
#else
#define BM2600PAD_VERSION "1.0.0"
#endif
#endif
#ifndef BM2600PAD_GIT
#ifdef RPIMULTIEMU_GIT
#define BM2600PAD_GIT RPIMULTIEMU_GIT
#else
#define BM2600PAD_GIT "dev"
#endif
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

enum osd_page {
	PAGE_MAIN = 0,
	PAGE_BROWSER,
	PAGE_OPTIONS,
	PAGE_CONTROLLERS,
	PAGE_CTRL_TEST,
	PAGE_VIDEO,
	PAGE_AUDIO,
	PAGE_SYSTEM
};

#define MAX_ENTRIES  512
#define NAME_MAX_LEN 96
#define PATH_MAX_LEN 256

struct browser_entry {
	char name[NAME_MAX_LEN];
	int  is_dir;
};

static int osd_open = 0;
static enum osd_page cur_page = PAGE_MAIN;
static int sel_index = 0;
static int scroll_top = 0;
static char status_banner[64] = "";

static char browse_dir[PATH_MAX_LEN] = "/atari2600/roms";
static struct browser_entry entries[MAX_ENTRIES];
static int entry_count = 0;
static int browser_dirty = 1;

static int is_supported_rom(const char *name)
{
	const char *dot = strrchr(name, '.');
	if (!dot)
		return 0;
	return strcasecmp(dot, ".a26") == 0 ||
	       strcasecmp(dot, ".bin") == 0 ||
	       strcasecmp(dot, ".rom") == 0 ||
	       strcasecmp(dot, ".zip") == 0;
}

static int entry_cmp(const void *a, const void *b)
{
	const struct browser_entry *ea = (const struct browser_entry *)a;
	const struct browser_entry *eb = (const struct browser_entry *)b;
	if (ea->is_dir != eb->is_dir)
		return eb->is_dir - ea->is_dir;
	return strcasecmp(ea->name, eb->name);
}

static void add_entry(const char *name, int is_dir)
{
	if (entry_count >= MAX_ENTRIES)
		return;
	snprintf(entries[entry_count].name, NAME_MAX_LEN, "%s", name);
	entries[entry_count].is_dir = is_dir;
	entry_count++;
}

static int dir_exists(const char *path)
{
	struct stat st;
	return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

static void scan_directory(void)
{
	entry_count = 0;
	browser_dirty = 0;

	if (strcmp(browse_dir, "__VOLUMES__") == 0) {
		add_entry("SD:/atari2600/roms", 2);
		if (dir_exists("/roms"))
			add_entry("SD:/roms", 2);
		add_entry("SD:/", 2);
		for (int i = 0; i < HOST_USB_STICKS; i++) {
			if (host_usb_stick(i) != 0)
				add_entry(host_usb_root(i), 2);
		}
		sel_index = 0;
		scroll_top = 0;
		return;
	}

	DIR *d = opendir(browse_dir);
	if (!d && strcmp(browse_dir, "/atari2600/roms") == 0) {
		strcpy(browse_dir, "/roms");
		d = opendir(browse_dir);
	}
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
		char full[PATH_MAX_LEN + NAME_MAX_LEN];
		size_t blen = strlen(browse_dir);
		if (blen > 0 && browse_dir[blen - 1] == '/')
			snprintf(full, sizeof(full), "%s%s", browse_dir, de->d_name);
		else
			snprintf(full, sizeof(full), "%s/%s", browse_dir, de->d_name);

		struct stat st;
		int is_dir = (stat(full, &st) == 0 && S_ISDIR(st.st_mode));
		if (is_dir || is_supported_rom(de->d_name))
			add_entry(de->d_name, is_dir);
	}
	closedir(d);

	if (entry_count > 1)
		qsort(&entries[1], (size_t)(entry_count - 1), sizeof(entries[0]), entry_cmp);

	if (sel_index >= entry_count) sel_index = entry_count > 0 ? entry_count - 1 : 0;
	if (scroll_top > sel_index) scroll_top = sel_index;
}

static void navigate_up_dir(void)
{
	if (strcmp(browse_dir, "__VOLUMES__") == 0) {
		cur_page = PAGE_MAIN;
		sel_index = 0;
		return;
	}
	if (strcmp(browse_dir, "/") == 0 ||
	    (strlen(browse_dir) >= 2 && browse_dir[strlen(browse_dir) - 2] == ':' &&
	     browse_dir[strlen(browse_dir) - 1] == '/')) {
		strcpy(browse_dir, "__VOLUMES__");
		browser_dirty = 1;
		sel_index = 0;
		scroll_top = 0;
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
	sel_index = 0;
	scroll_top = 0;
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
	int mode = bm26_cfg.joy_mode[port];
	if (mode == BM26_GPIO_AUTO) {
		int is_pad = bm2600_gpio_port_paddles(port);
		snprintf(out, size, "%s", is_pad ? "Auto (Paddles)" : "Auto (Joystick)");
	} else if (mode == BM26_GPIO_PADDLES) {
		snprintf(out, size, "Paddles");
	} else {
		snprintf(out, size, "Joystick");
	}
}

static const char *paddle_range_label(int r)
{
	if (r == BM26_PADDLE_RANGE_1M4)  return "1.4M Wide";
	if (r == BM26_PADDLE_RANGE_850K) return "850k Tight";
	return "1.0M Authentic";
}

/* ---- Lifecycle ---------------------------------------------------------- */

void bm2600_osd_init(void)
{
	osd_open = 0;
	cur_page = PAGE_MAIN;
	sel_index = 0;
	scroll_top = 0;
	status_banner[0] = '\0';
	if (dir_exists("/atari2600/roms"))
		strcpy(browse_dir, "/atari2600/roms");
	else if (dir_exists("/roms"))
		strcpy(browse_dir, "/roms");
	else
		strcpy(browse_dir, "/");
	browser_dirty = 1;
}

void bm2600_osd_open_menu(void)
{
	osd_open = 1;
	cur_page = PAGE_MAIN;
	sel_index = 0;
	status_banner[0] = '\0';
	bm2600_input_flush();
}

void bm2600_osd_open_browser(void)
{
	osd_open = 1;
	cur_page = PAGE_BROWSER;
	sel_index = 0;
	scroll_top = 0;
	browser_dirty = 1;
	status_banner[0] = '\0';
	bm2600_input_flush();
}

void bm2600_osd_close(void)
{
	osd_open = 0;
	status_banner[0] = '\0';
	bm2600_input_flush();
}

int bm2600_osd_is_open(void)      { return osd_open; }
int bm2600_osd_is_test_mode(void) { return osd_open && cur_page == PAGE_CTRL_TEST; }

static int page_item_count(enum osd_page page)
{
	switch (page) {
	case PAGE_MAIN:        return 12;
	case PAGE_BROWSER:     return entry_count;
	case PAGE_OPTIONS:     return 4;
	case PAGE_CONTROLLERS: return 6;
	case PAGE_CTRL_TEST:   return 0;
	case PAGE_VIDEO:       return host_display_resolution_choice() ? 5 : 4;
	case PAGE_AUDIO:       return 2;
	case PAGE_SYSTEM:      return 3;
	default:               return 0;
	}
}

static void handle_menu_action(int dir)
{
	status_banner[0] = '\0';

	if (cur_page == PAGE_MAIN) {
		switch (sel_index) {
		case 0: /* Resume Game */
			if (bm2600_is_cart_loaded())
				bm2600_osd_close();
			else
				snprintf(status_banner, sizeof(status_banner), "Load a ROM first!");
			break;
		case 1: /* Browse Games */
			cur_page = PAGE_BROWSER;
			sel_index = 0;
			scroll_top = 0;
			browser_dirty = 1;
			break;
		case 2: /* Console Reset (Start) */
			if (bm2600_is_cart_loaded()) {
				bm2600_pulse_console_reset();
				bm2600_osd_close();
			}
			break;
		case 3: /* Console Select */
			if (bm2600_is_cart_loaded()) {
				bm2600_pulse_console_select();
				bm2600_osd_close();
			}
			break;
		case 4: /* Save State Slot */
			if (dir != 0) {
				bm26_cfg.state_slot = (bm26_cfg.state_slot + dir + 10) % 10;
			} else if (bm2600_is_cart_loaded()) {
				if (bm2600_save_state(bm26_cfg.state_slot))
					snprintf(status_banner, sizeof(status_banner), "Saved slot %d", bm26_cfg.state_slot);
				else
					snprintf(status_banner, sizeof(status_banner), "Save failed!");
			}
			break;
		case 5: /* Load State Slot */
			if (dir != 0) {
				bm26_cfg.state_slot = (bm26_cfg.state_slot + dir + 10) % 10;
			} else if (bm2600_is_cart_loaded()) {
				if (bm2600_load_state(bm26_cfg.state_slot)) {
					bm2600_show_toast("State Loaded");
					bm2600_osd_close();
				} else {
					snprintf(status_banner, sizeof(status_banner), "No state in slot %d", bm26_cfg.state_slot);
				}
			}
			break;
		case 6: /* Controllers & Paddles */
			cur_page = PAGE_CONTROLLERS;
			sel_index = 0;
			break;
		case 7: /* Switches & Palette */
			cur_page = PAGE_OPTIONS;
			sel_index = 0;
			break;
		case 8: /* Video & Display */
			cur_page = PAGE_VIDEO;
			sel_index = 0;
			break;
		case 9: /* Audio Settings */
			cur_page = PAGE_AUDIO;
			sel_index = 0;
			break;
		case 10: /* Save Settings */
			if (bm2600_save_config())
				snprintf(status_banner, sizeof(status_banner), "Saved SD:/bm2600pad.cfg");
			else
				snprintf(status_banner, sizeof(status_banner), "Failed to save config!");
			break;
		case 11: /* System & Power */
			cur_page = PAGE_SYSTEM;
			sel_index = 0;
			break;
		default:
			break;
		}
		return;
	}

	if (cur_page == PAGE_BROWSER) {
		if (dir != 0 || sel_index < 0 || sel_index >= entry_count)
			return;
		struct browser_entry *e = &entries[sel_index];
		if (e->is_dir == 2) {
			if (strncmp(e->name, "SD:/", 4) == 0)
				snprintf(browse_dir, sizeof(browse_dir), "%s", e->name + 3);
			else
				snprintf(browse_dir, sizeof(browse_dir), "%s", e->name);
			browser_dirty = 1;
			sel_index = 0;
			scroll_top = 0;
		} else if (e->is_dir == 1) {
			if (strcmp(e->name, "..") == 0) {
				navigate_up_dir();
			} else {
				char next[PATH_MAX_LEN];
				size_t blen = strlen(browse_dir);
				if (blen > 0 && browse_dir[blen - 1] == '/')
					snprintf(next, sizeof(next), "%s%s", browse_dir, e->name);
				else
					snprintf(next, sizeof(next), "%s/%s", browse_dir, e->name);
				snprintf(browse_dir, sizeof(browse_dir), "%s", next);
				browser_dirty = 1;
				sel_index = 0;
				scroll_top = 0;
			}
		} else {
			char full[PATH_MAX_LEN + NAME_MAX_LEN];
			size_t blen = strlen(browse_dir);
			if (blen > 0 && browse_dir[blen - 1] == '/')
				snprintf(full, sizeof(full), "%s%s", browse_dir, e->name);
			else
				snprintf(full, sizeof(full), "%s/%s", browse_dir, e->name);
			if (bm2600_load_cart(full))
				bm2600_osd_close();
			else
				snprintf(status_banner, sizeof(status_banner), "Failed to load ROM!");
		}
		return;
	}

	if (cur_page == PAGE_CONTROLLERS) {
		int step = dir ? dir : 1;
		switch (sel_index) {
		case 0: /* Port 1 GPIO Mode */
			bm26_cfg.joy_mode[0] = (bm26_cfg.joy_mode[0] + step + 3) % 3;
			bm2600_apply_controller_modes();
			break;
		case 1: /* Port 2 GPIO Mode */
			bm26_cfg.joy_mode[1] = (bm26_cfg.joy_mode[1] + step + 3) % 3;
			bm2600_apply_controller_modes();
			break;
		case 2: /* Paddle Sweep Range */
			bm26_cfg.paddle_range = (bm26_cfg.paddle_range + step + 3) % 3;
			break;
		case 3: /* Swap P1/P2 Ports */
			bm26_cfg.swap_ports = !bm26_cfg.swap_ports;
			bm2600_apply_controller_modes();
			break;
		case 4: /* GPIO Controllers (reboot) */
			toggle_host_bool("gpio_joysticks", 1);
			snprintf(status_banner, sizeof(status_banner), "Save Settings + Reboot to apply");
			break;
		case 5: /* Controller & Paddle Test */
			if (dir == 0) {
				cur_page = PAGE_CTRL_TEST;
				bm2600_input_flush();
			}
			break;
		}
		return;
	}

	if (cur_page == PAGE_OPTIONS) {
		switch (sel_index) {
		case 0:
			bm26_cfg.palette = !bm26_cfg.palette;
			bm2600_apply_palette();
			bm2600_apply_osd_palette();
			break;
		case 1:
			bm26_cfg.tv_color = !bm26_cfg.tv_color;
			break;
		case 2:
			bm26_cfg.left_diff_b = !bm26_cfg.left_diff_b;
			break;
		case 3:
			bm26_cfg.right_diff_b = !bm26_cfg.right_diff_b;
			break;
		}
		return;
	}

	if (cur_page == PAGE_VIDEO) {
		static const char *const vsync_vals[3] = {"auto", "on", "off"};
		static const char *const res_vals[3]   = {"auto", "1280x720", "1920x1080"};
		switch (sel_index) {
		case 0: toggle_host_bool("crt_shader", 0); break;
		case 1: toggle_host_bool("smooth", 0); break;
		case 2: toggle_host_bool("crt_curvature", 0); break;
		case 3: cycle_option("vsync", "auto", vsync_vals, 3, dir ? dir : 1); break;
		case 4: cycle_option("resolution", "auto", res_vals, 3, dir ? dir : 1); break;
		}
		snprintf(status_banner, sizeof(status_banner), "Save Settings + Reboot to apply");
		return;
	}

	if (cur_page == PAGE_AUDIO) {
		static const char *const aud_vals[3] = {"auto", "hdmi", "analog"};
		switch (sel_index) {
		case 0:
			cycle_option("audio_out", "auto", aud_vals, 3, dir ? dir : 1);
			snprintf(status_banner, sizeof(status_banner), "Save Settings + Reboot to apply");
			break;
		case 1: {
			int vol = host_option_int("volume", 100);
			vol += (dir < 0) ? -10 : 10;
			if (vol > 100) vol = 0;
			if (vol < 0) vol = 100;
			char vbuf[16];
			snprintf(vbuf, sizeof(vbuf), "%d", vol);
			host_option_set("volume", vbuf);
			snprintf(status_banner, sizeof(status_banner), "Save Settings + Reboot to apply");
			break;
		}
		}
		return;
	}

	if (cur_page == PAGE_SYSTEM) {
		switch (sel_index) {
		case 0: {
			int dst = (host_log_destination() + (dir < 0 ? 2 : 1)) % 3;
			host_set_log_destination(dst);
			static const char *const names[3] = {"off", "uart", "file"};
			host_option_set("enable_logging", names[dst]);
			break;
		}
		case 1:
			bm2600_save_config();
			host_reboot();
			break;
		case 2:
			bm2600_save_config();
			host_power_off();
			break;
		}
	}
}

void bm2600_osd_handle_nav(enum bm2600_nav nav)
{
	if (!osd_open)
		return;

	if (cur_page == PAGE_CTRL_TEST) {
		if (nav == BM26_NAV_BACK || nav == BM26_NAV_MENU) {
			cur_page = PAGE_CONTROLLERS;
			sel_index = 5;
			bm2600_input_flush();
		}
		return;
	}

	if (cur_page == PAGE_BROWSER && browser_dirty)
		scan_directory();

	int count = page_item_count(cur_page);
	switch (nav) {
	case BM26_NAV_UP:
		if (count > 0)
			sel_index = (sel_index + count - 1) % count;
		break;
	case BM26_NAV_DOWN:
		if (count > 0)
			sel_index = (sel_index + 1) % count;
		break;
	case BM26_NAV_PGUP:
		if (cur_page == PAGE_BROWSER && count > 0) {
			sel_index -= 10;
			if (sel_index < 0) sel_index = 0;
		}
		break;
	case BM26_NAV_PGDN:
		if (cur_page == PAGE_BROWSER && count > 0) {
			sel_index += 10;
			if (sel_index >= count) sel_index = count - 1;
		}
		break;
	case BM26_NAV_LEFT:
		handle_menu_action(-1);
		break;
	case BM26_NAV_RIGHT:
		handle_menu_action(1);
		break;
	case BM26_NAV_OK:
		handle_menu_action(0);
		break;
	case BM26_NAV_BACK:
		if (cur_page == PAGE_BROWSER) {
			navigate_up_dir();
		} else if (cur_page != PAGE_MAIN) {
			cur_page = PAGE_MAIN;
			sel_index = 0;
			status_banner[0] = '\0';
		} else if (bm2600_is_cart_loaded()) {
			bm2600_osd_close();
		}
		break;
	case BM26_NAV_MENU:
		if (bm2600_is_cart_loaded())
			bm2600_osd_close();
		else if (cur_page != PAGE_MAIN) {
			cur_page = PAGE_MAIN;
			sel_index = 0;
		}
		break;
	default:
		break;
	}
}

/* ---- Drawing primitives ------------------------------------------------- */

static void fill_rect(uint8_t *fb, int pitch, int vx, int vy, int vw, int vh,
                      int x, int y, int w, int h, uint8_t col)
{
	if (x < 0) { w += x; x = 0; }
	if (y < 0) { h += y; y = 0; }
	if (x + w > vw) w = vw - x;
	if (y + h > vh) h = vh - y;
	if (w <= 0 || h <= 0)
		return;
	for (int iy = 0; iy < h; iy++)
		memset(fb + (vy + y + iy) * pitch + (vx + x), col, (size_t)w);
}

static void draw_char(uint8_t *fb, int pitch, int vx, int vy, int vw, int vh,
                      int x, int y, char c, uint8_t fg, int bg)
{
	if ((unsigned char)c < 32 || (unsigned char)c > 126)
		c = '?';
	const uint8_t *g = font8x8[(unsigned char)c - 32];
	for (int r = 0; r < 8; r++) {
		int py = y + r;
		if (py < 0 || py >= vh)
			continue;
		uint8_t bits = g[r];
		uint8_t *row = fb + (vy + py) * pitch + vx;
		for (int col = 0; col < 8; col++) {
			int px = x + col;
			if (px < 0 || px >= vw)
				continue;
			if (bits & (0x80u >> col))
				row[px] = fg;
			else if (bg >= 0)
				row[px] = (uint8_t)bg;
		}
	}
}

static void draw_str(uint8_t *fb, int pitch, int vx, int vy, int vw, int vh,
                     int x, int y, const char *s, uint8_t fg, int bg, int max_chars)
{
	int n = 0;
	while (*s && (max_chars <= 0 || n < max_chars)) {
		draw_char(fb, pitch, vx, vy, vw, vh, x + n * 8, y, *s++, fg, bg);
		n++;
	}
}

static void render_header(uint8_t *fb, int pitch, int vx, int vy, int vw, int vh,
                          const char *title)
{
	fill_rect(fb, pitch, vx, vy, vw, vh, 0, 0, vw, vh, BM26_COL_BG);
	fill_rect(fb, pitch, vx, vy, vw, vh, 6, 6, vw - 12, vh - 12, BM26_COL_PANEL);
	fill_rect(fb, pitch, vx, vy, vw, vh, 6, 6, vw - 12, 18, BM26_COL_HEADER);
	draw_str(fb, pitch, vx, vy, vw, vh, 12, 11, title, BM26_COL_TEXT, -1, 36);
}

static void render_footer(uint8_t *fb, int pitch, int vx, int vy, int vw, int vh,
                          const char *hint)
{
	if (status_banner[0] != '\0')
		draw_str(fb, pitch, vx, vy, vw, vh, 12, vh - 24, status_banner, BM26_COL_ACCENT, -1, 37);
	draw_str(fb, pitch, vx, vy, vw, vh, 12, vh - 14, hint, BM26_COL_MUTED, -1, 37);
}

static void render_row(uint8_t *fb, int pitch, int vx, int vy, int vw, int vh,
                       int y, int selected, const char *label, const char *val)
{
	if (selected)
		fill_rect(fb, pitch, vx, vy, vw, vh, 10, y - 2, vw - 20, 12, BM26_COL_SEL_BG);
	int has_val = (val && val[0]);
	draw_str(fb, pitch, vx, vy, vw, vh, 14, y, label,
	         selected ? BM26_COL_ACCENT : BM26_COL_TEXT, -1, has_val ? 22 : 36);
	if (has_val) {
		int len = (int)strlen(val);
		if (len > 16) len = 16;
		draw_str(fb, pitch, vx, vy, vw, vh, vw - 14 - len * 8, y, val,
		         selected ? BM26_COL_TEXT : BM26_COL_MUTED, -1, 16);
	}
}

static void draw_pot_bar(uint8_t *fb, int pitch, int vx, int vy, int vw, int vh,
                         int x, int y, int w, int pot)
{
	fill_rect(fb, pitch, vx, vy, vw, vh, x, y, w, 7, BM26_COL_BORDER);
	fill_rect(fb, pitch, vx, vy, vw, vh, x + 1, y + 1, w - 2, 5, BM26_COL_BG);
	if (pot >= 0) {
		if (pot > 228) pot = 228;
		/* POT 0 = full CW (right), POT 228 = full CCW (left) -> invert for L..R bar */
		int fill = ((228 - pot) * (w - 2) + 114) / 228;
		if (fill < 2) fill = 2;
		fill_rect(fb, pitch, vx, vy, vw, vh, x + 1, y + 1, fill, 5, BM26_COL_OK);
	}
}

void bm2600_osd_render(uint8_t *fb, int pitch, int vx, int vy, int vw, int vh)
{
	if (cur_page == PAGE_BROWSER && browser_dirty)
		scan_directory();

	char buf[64];

	if (cur_page == PAGE_MAIN) {
		render_header(fb, pitch, vx, vy, vw, vh, "BM2600Pad  ATARI 2600 (STELLA)");
		snprintf(buf, sizeof(buf), "Cart: %s", bm2600_cart_name());
		draw_str(fb, pitch, vx, vy, vw, vh, 12, 27, buf, BM26_COL_MUTED, -1, 37);

		char sslot[16];
		snprintf(sslot, sizeof(sslot), "< Slot %d >", bm26_cfg.state_slot);
		const char *items[12] = {
			"Resume Game",
			"Browse Games (/atari2600/roms)",
			"Console Reset (Start Game)",
			"Console Select (Game Mode)",
			"Save State",
			"Load State",
			"Controllers & Paddles",
			"Switches & Palette",
			"Video & Display",
			"Audio Settings",
			"Save Settings",
			"System / Reboot / Power Off"
		};
		for (int i = 0; i < 12; i++) {
			const char *val = (i == 4 || i == 5) ? sslot : "";
			render_row(fb, pitch, vx, vy, vw, vh, 40 + i * 13, sel_index == i, items[i], val);
		}
		render_footer(fb, pitch, vx, vy, vw, vh, "Enter/A: Select   F1/Esc: Resume");
		return;
	}

	if (cur_page == PAGE_BROWSER) {
		render_header(fb, pitch, vx, vy, vw, vh, "ATARI 2600 ROM BROWSER");
		const char *dlabel = (strcmp(browse_dir, "__VOLUMES__") == 0) ? "Select Drive:" : browse_dir;
		draw_str(fb, pitch, vx, vy, vw, vh, 12, 27, dlabel, BM26_COL_ACCENT, -1, 37);

		int visible = 13;
		if (sel_index < scroll_top) scroll_top = sel_index;
		if (sel_index >= scroll_top + visible) scroll_top = sel_index - visible + 1;

		if (entry_count == 0) {
			draw_str(fb, pitch, vx, vy, vw, vh, 16, 60, "No .a26 / .bin / .rom / .zip found.", BM26_COL_MUTED, -1, 36);
		} else {
			for (int i = 0; i < visible && scroll_top + i < entry_count; i++) {
				int idx = scroll_top + i;
				int y = 42 + i * 13;
				int sel = (idx == sel_index);
				if (sel)
					fill_rect(fb, pitch, vx, vy, vw, vh, 10, y - 2, vw - 20, 12, BM26_COL_SEL_BG);
				if (entries[idx].is_dir) {
					snprintf(buf, sizeof(buf), "[%s]", entries[idx].name);
					draw_str(fb, pitch, vx, vy, vw, vh, 14, y, buf,
					         sel ? BM26_COL_ACCENT : BM26_COL_OK, -1, 36);
				} else {
					draw_str(fb, pitch, vx, vy, vw, vh, 14, y, entries[idx].name,
					         sel ? BM26_COL_ACCENT : BM26_COL_TEXT, -1, 36);
				}
			}
		}
		render_footer(fb, pitch, vx, vy, vw, vh, "A/Enter: Load  B/Bksp: Up  F1: Menu");
		return;
	}

	if (cur_page == PAGE_CONTROLLERS) {
		char m1[24], m2[24];
		format_gpio_mode_label(0, m1, sizeof(m1));
		format_gpio_mode_label(1, m2, sizeof(m2));
		render_header(fb, pitch, vx, vy, vw, vh, "CONTROLLERS & GPIO PADDLES");
		int y = 36;
		render_row(fb, pitch, vx, vy, vw, vh, y +  0, sel_index == 0, "Port 1 GPIO Mode", m1);
		render_row(fb, pitch, vx, vy, vw, vh, y + 15, sel_index == 1, "Port 2 GPIO Mode", m2);
		render_row(fb, pitch, vx, vy, vw, vh, y + 30, sel_index == 2, "Paddle Sweep Range", paddle_range_label(bm26_cfg.paddle_range));
		render_row(fb, pitch, vx, vy, vw, vh, y + 45, sel_index == 3, "Swap P1/P2 Ports", bm26_cfg.swap_ports ? "On" : "Off");
		render_row(fb, pitch, vx, vy, vw, vh, y + 60, sel_index == 4, "GPIO Controllers*", option_bool("gpio_joysticks", 1) ? "On" : "Off");
		render_row(fb, pitch, vx, vy, vw, vh, y + 75, sel_index == 5, "Controller & Paddle Test", ">");

		snprintf(buf, sizeof(buf), "Cart Jacks: L=%s  R=%s",
		         bm2600_cart_port_type(0), bm2600_cart_port_type(1));
		draw_str(fb, pitch, vx, vy, vw, vh, 12, 134, buf, BM26_COL_ACCENT, -1, 37);
		draw_str(fb, pitch, vx, vy, vw, vh, 12, 148, "DE-9 J1/J2: Auto switches Joy/Paddles", BM26_COL_MUTED, -1, 37);
#if defined(RASPPI) && RASPPI == 4
		draw_str(fb, pitch, vx, vy, vw, vh, 12, 160, "RP2040-Zero UART4 (GPIO 9, 921600)", BM26_COL_MUTED, -1, 37);
#else
		draw_str(fb, pitch, vx, vy, vw, vh, 12, 160, "RP2040-Zero UART3 (GPIO 9, 921600)", BM26_COL_MUTED, -1, 37);
#endif
		draw_str(fb, pitch, vx, vy, vw, vh, 12, 172, "Pad: Start=Reset Sel=Select Sel+St=OSD", BM26_COL_MUTED, -1, 37);
		render_footer(fb, pitch, vx, vy, vw, vh, "Left/Right: Change  *Needs Reboot");
		return;
	}

	if (cur_page == PAGE_CTRL_TEST) {
		render_header(fb, pitch, vx, vy, vw, vh, "LIVE CONTROLLER & PADDLE TEST");

		for (int port = 0; port < 2; port++) {
			int base_y = 32 + port * 74;
			int gpio = host_gpio_joystick(port);
			int p0 = host_gpio_paddle(port, 0);
			int p1 = host_gpio_paddle(port, 1);
			int is_pad = bm2600_gpio_port_paddles(port);
			char mode_lbl[24];
			format_gpio_mode_label(port, mode_lbl, sizeof(mode_lbl));

			snprintf(buf, sizeof(buf), "DE-9 Port %d (J%d): %s", port + 1, port + 1, mode_lbl);
			draw_str(fb, pitch, vx, vy, vw, vh, 12, base_y, buf,
			         is_pad ? BM26_COL_OK : BM26_COL_ACCENT, -1, 37);

			snprintf(buf, sizeof(buf), "Joy: %s %s %s %s %s",
			         (gpio & HOST_JOY_UP)    ? "UP" : "--",
			         (gpio & HOST_JOY_DOWN)  ? "DN" : "--",
			         (gpio & HOST_JOY_LEFT)  ? "LT" : "--",
			         (gpio & HOST_JOY_RIGHT) ? "RT" : "--",
			         (gpio & HOST_JOY_FIRE)  ? "FIRE" : "----");
			draw_str(fb, pitch, vx, vy, vw, vh, 14, base_y + 13, buf, BM26_COL_TEXT, -1, 36);

			char s0[16], s1[16];
			if (p0 >= 0) snprintf(s0, sizeof(s0), "%3d", p0 > 228 ? 228 : p0); else strcpy(s0, "---");
			if (p1 >= 0) snprintf(s1, sizeof(s1), "%3d", p1 > 228 ? 228 : p1); else strcpy(s1, "---");

			snprintf(buf, sizeof(buf), "POT%d:%s BtnA:%s",
			         port * 2, s0, (gpio & HOST_JOY_LEFT) ? "ON " : "off");
			draw_str(fb, pitch, vx, vy, vw, vh, 14, base_y + 27, buf, BM26_COL_MUTED, -1, 20);
			draw_pot_bar(fb, pitch, vx, vy, vw, vh, 174, base_y + 27, 130, p0);

			snprintf(buf, sizeof(buf), "POT%d:%s BtnB:%s",
			         port * 2 + 1, s1, (gpio & HOST_JOY_RIGHT) ? "ON " : "off");
			draw_str(fb, pitch, vx, vy, vw, vh, 14, base_y + 41, buf, BM26_COL_MUTED, -1, 20);
			draw_pot_bar(fb, pitch, vx, vy, vw, vh, 174, base_y + 41, 130, p1);
		}

		int usb_count = 0;
		for (int i = 0; i < HOST_PADS; i++) {
			if (host_pad_state(i) >= 0)
				usb_count++;
		}
		int p1_slot = bm2600_usb_pad_for_player(0);
		int p2_slot = bm2600_usb_pad_for_player(1);
		char p1s[8], p2s[8];
		if (p1_slot >= 0) snprintf(p1s, sizeof(p1s), "#%d", p1_slot + 1); else strcpy(p1s, "--");
		if (p2_slot >= 0) snprintf(p2s, sizeof(p2s), "#%d", p2_slot + 1); else strcpy(p2s, "--");
		snprintf(buf, sizeof(buf), "USB Pads: %d  (P1:%s P2:%s)", usb_count, p1s, p2s);
		draw_str(fb, pitch, vx, vy, vw, vh, 12, 184, buf, BM26_COL_MUTED, -1, 37);
		const char *bridge_str = "Offline / Idle";
		if (bm2600_gpio_paddle_present(0) || bm2600_gpio_paddle_present(1))
			bridge_str = "Online (Paddles)";
		else if (host_gpio_paddles_online())
			bridge_str = "Online (No Paddles)";
#if defined(RASPPI) && RASPPI == 4
		snprintf(buf, sizeof(buf), "UART4 Bridge: %s", bridge_str);
#else
		snprintf(buf, sizeof(buf), "UART3 Bridge: %s", bridge_str);
#endif
		draw_str(fb, pitch, vx, vy, vw, vh, 12, 198, buf, BM26_COL_TEXT, -1, 37);

		render_footer(fb, pitch, vx, vy, vw, vh, "Esc / Bksp / Pad B: Back");
		return;
	}

	if (cur_page == PAGE_OPTIONS) {
		render_header(fb, pitch, vx, vy, vw, vh, "ATARI 2600 SWITCHES & PALETTE");
		int y = 38;
		render_row(fb, pitch, vx, vy, vw, vh, y +  0, sel_index == 0, "Color Palette", bm26_cfg.palette ? "Z26" : "Standard");
		render_row(fb, pitch, vx, vy, vw, vh, y + 16, sel_index == 1, "TV Type (F4)", bm26_cfg.tv_color ? "Color" : "B&W");
		render_row(fb, pitch, vx, vy, vw, vh, y + 32, sel_index == 2, "Left Diff (F5)", bm26_cfg.left_diff_b ? "B (Novice)" : "A (Pro)");
		render_row(fb, pitch, vx, vy, vw, vh, y + 48, sel_index == 3, "Right Diff (F6)", bm26_cfg.right_diff_b ? "B (Novice)" : "A (Pro)");
		if (bm2600_is_cart_loaded()) {
			draw_str(fb, pitch, vx, vy, vw, vh, 12, 124, bm2600_cart_info(), BM26_COL_MUTED, -1, 37);
			snprintf(buf, sizeof(buf), "Controllers: L=%s  R=%s",
			         bm2600_cart_port_type(0), bm2600_cart_port_type(1));
			draw_str(fb, pitch, vx, vy, vw, vh, 12, 140, buf, BM26_COL_ACCENT, -1, 37);
		}
		render_footer(fb, pitch, vx, vy, vw, vh, "Left/Right/Enter: Change  B: Back");
		return;
	}

	if (cur_page == PAGE_VIDEO) {
#if defined(RASPPI) && RASPPI == 4
		render_header(fb, pitch, vx, vy, vw, vh, "VIDEO & DISPLAY (PI 4)");
#else
		render_header(fb, pitch, vx, vy, vw, vh, "VIDEO & DISPLAY (PI 5)");
#endif
		int y = 38;
		render_row(fb, pitch, vx, vy, vw, vh, y +  0, sel_index == 0, "CRT Shader*", option_bool("crt_shader", 0) ? "On" : "Off");
		render_row(fb, pitch, vx, vy, vw, vh, y + 16, sel_index == 1, "Smooth Scaling*", option_bool("smooth", 0) ? "On" : "Off");
		render_row(fb, pitch, vx, vy, vw, vh, y + 32, sel_index == 2, "CRT Curvature*", option_bool("crt_curvature", 0) ? "On" : "Off");
		render_row(fb, pitch, vx, vy, vw, vh, y + 48, sel_index == 3, "VSync Lock*", host_option("vsync", "auto"));
		if (host_display_resolution_choice())
			render_row(fb, pitch, vx, vy, vw, vh, y + 64, sel_index == 4, "Pi 5 Resolution*", host_option("resolution", "auto"));
		snprintf(buf, sizeof(buf), "Out: %.2fHz  2600: %.2fHz (%s)",
		         bm2600_display_hz(), bm2600_target_fps(),
		         bm2600_vsync_locked() ? "LOCK" : "TMR");
		draw_str(fb, pitch, vx, vy, vw, vh, 12, vh - 36, buf, BM26_COL_MUTED, -1, 37);
		render_footer(fb, pitch, vx, vy, vw, vh, "Left/Right: Change  *Needs Reboot");
		return;
	}

	if (cur_page == PAGE_AUDIO) {
		char vbuf[16];
		snprintf(vbuf, sizeof(vbuf), "%d%%", host_option_int("volume", 100));
		render_header(fb, pitch, vx, vy, vw, vh, "AUDIO SETTINGS");
		int y = 38;
		render_row(fb, pitch, vx, vy, vw, vh, y +  0, sel_index == 0, "Audio Output*", host_option("audio_out", "auto"));
		render_row(fb, pitch, vx, vy, vw, vh, y + 16, sel_index == 1, "Volume*", vbuf);
		draw_str(fb, pitch, vx, vy, vw, vh, 12, 108, "HDMI Audio: 48 kHz DRC synced to TIA", BM26_COL_MUTED, -1, 37);
		draw_str(fb, pitch, vx, vy, vw, vh, 12, 124, "Keys: F2=Reset F3=Select F4=Color", BM26_COL_MUTED, -1, 37);
		draw_str(fb, pitch, vx, vy, vw, vh, 12, 138, "      F5/F6=Diff F7/F8=Save/Load", BM26_COL_MUTED, -1, 37);
		render_footer(fb, pitch, vx, vy, vw, vh, "Left/Right: Change  *Needs Reboot");
		return;
	}

	if (cur_page == PAGE_SYSTEM) {
		static const char *const log_names[3] = {"Off", "UART", "File"};
		int dst = host_log_destination();
		if (dst < 0 || dst > 2) dst = 0;

		render_header(fb, pitch, vx, vy, vw, vh, "SYSTEM & ABOUT");
		int y = 38;
		render_row(fb, pitch, vx, vy, vw, vh, y +  0, sel_index == 0, "Logging", log_names[dst]);
		render_row(fb, pitch, vx, vy, vw, vh, y + 16, sel_index == 1, "Reboot (Boot Menu)", "");
		render_row(fb, pitch, vx, vy, vw, vh, y + 32, sel_index == 2, "Shut Down Raspberry Pi", "");

		draw_str(fb, pitch, vx, vy, vw, vh, 12, 118, "BM2600Pad v" BM2600PAD_VERSION " (" BM2600PAD_GIT ")", BM26_COL_ACCENT, -1, 37);
		draw_str(fb, pitch, vx, vy, vw, vh, 12, 132, "Atari 2600 VCS (Stella Core, GPL-2)", BM26_COL_MUTED, -1, 37);
		draw_str(fb, pitch, vx, vy, vw, vh, 12, 146, "BM800Pad Dual DE-9 + RP2040 Paddles", BM26_COL_MUTED, -1, 37);
		draw_str(fb, pitch, vx, vy, vw, vh, 12, 160, host_model_name(), BM26_COL_MUTED, -1, 37);
		render_footer(fb, pitch, vx, vy, vw, vh, "Enter/A: Confirm   B/Esc: Back");
	}
}

void bm2600_osd_draw_toast(uint8_t *fb, int pitch, int vx, int vy, int vw, int vh,
                           const char *msg)
{
	if (!msg || msg[0] == '\0')
		return;
	int len = (int)strlen(msg);
	if (len > 34) len = 34;
	int box_w = len * 8 + 12;
	int box_x = (vw - box_w) / 2;
	int box_y = vh - 22;
	fill_rect(fb, pitch, vx, vy, vw, vh, box_x, box_y, box_w, 14, BM26_COL_HEADER);
	draw_str(fb, pitch, vx, vy, vw, vh, box_x + 6, box_y + 3, msg, BM26_COL_TEXT, -1, len);
}
