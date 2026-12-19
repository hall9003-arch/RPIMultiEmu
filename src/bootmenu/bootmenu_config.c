/*
 * bootmenu_config.c - tryboot.txt generator and bootmenu.cfg persistence.
 *
 * RPIMultiEmu Boot Menu (BM7800 + BM800Pad + BMC64 + BMColeco + BM2600Pad + BMFBNeo + BMFBNeoFull)
 * for Raspberry Pi 5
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

#include "bootmenu_config.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void bm_bootmenu_defaults(struct bm_bootmenu_settings *s)
{
	if (!s)
		return;
	s->last_target = BM_TARGET_BM7800;
	s->timeout_seconds = 0;
}

static char *trim_line(char *p)
{
	size_t len;
	while (*p == ' ' || *p == '\t')
		p++;
	len = strlen(p);
	while (len > 0 && (p[len - 1] == ' ' || p[len - 1] == '\t' ||
	                   p[len - 1] == '\r' || p[len - 1] == '\n'))
		p[--len] = '\0';
	return p;
}

void bm_bootmenu_parse_cfg(const char *text, struct bm_bootmenu_settings *s)
{
	const char *p;
	if (!text || !s)
		return;
	p = text;
	while (*p) {
		char line[96];
		size_t i = 0;
		char *k, *v;
		while (*p && *p != '\n' && i + 1 < sizeof(line))
			line[i++] = *p++;
		while (*p && *p != '\n')
			p++;
		if (*p == '\n')
			p++;
		line[i] = '\0';

		k = trim_line(line);
		if (*k == '\0' || *k == '#')
			continue;
		v = strchr(k, '=');
		if (!v)
			continue;
		*v++ = '\0';
		k = trim_line(k);
		v = trim_line(v);

		if (strcmp(k, "last") == 0) {
			if (strcmp(v, "bm800pad") == 0 || strcmp(v, "bma800xl") == 0 || strcmp(v, "1") == 0)
				s->last_target = BM_TARGET_BM800PAD;
			else if (strcmp(v, "bmc64") == 0 || strcmp(v, "2") == 0)
				s->last_target = BM_TARGET_BMC64;
			else if (strcmp(v, "bmcoleco") == 0 || strcmp(v, "3") == 0)
				s->last_target = BM_TARGET_BMCOLECO;
			else if (strcmp(v, "bm2600pad") == 0 || strcmp(v, "bm2600") == 0 || strcmp(v, "4") == 0)
				s->last_target = BM_TARGET_BM2600PAD;
			else if (strcmp(v, "bmfbneo") == 0 || strcmp(v, "5") == 0)
				s->last_target = BM_TARGET_BMFBNEO;
			else if (strcmp(v, "bmfbneofull") == 0 || strcmp(v, "fbneofull") == 0 || strcmp(v, "6") == 0)
				s->last_target = BM_TARGET_BMFBNEOFULL;
			else
				s->last_target = BM_TARGET_BM7800;
		} else if (strcmp(k, "timeout") == 0) {
			int t = atoi(v);
			if (t < 0) t = 0;
			if (t > 60) t = 60;
			s->timeout_seconds = t;
		}
	}
}

static const char *target_cfg_key(int target)
{
	switch (target) {
	case BM_TARGET_BM800PAD: return "bm800pad";
	case BM_TARGET_BMC64:    return "bmc64";
	case BM_TARGET_BMCOLECO: return "bmcoleco";
	case BM_TARGET_BM2600PAD: return "bm2600pad";
	case BM_TARGET_BMFBNEO:     return "bmfbneo";
	case BM_TARGET_BMFBNEOFULL: return "bmfbneofull";
	default:                    return "bm7800";
	}
}

const char *bm_bootmenu_target_name(enum bm_boot_target target)
{
	switch (target) {
	case BM_TARGET_BM800PAD: return "BM800Pad";
	case BM_TARGET_BMC64:    return "BMC64";
	case BM_TARGET_BMCOLECO: return "BMColeco";
	case BM_TARGET_BM2600PAD: return "BM2600Pad";
	case BM_TARGET_BMFBNEO:     return "BMFBNeo";
	case BM_TARGET_BMFBNEOFULL: return "BMFBNeoFull";
	default:                    return "BM7800";
	}
}

int bm_bootmenu_format_cfg(const struct bm_bootmenu_settings *s, char *out, size_t out_size)
{
	if (!s || !out || out_size == 0)
		return -1;
	return snprintf(out, out_size,
	                "# RPIMultiEmu Boot Menu settings\r\n"
	                "last=%s\r\n"
	                "timeout=%d\r\n",
	                target_cfg_key(s->last_target), s->timeout_seconds);
}

const char *bm_bootmenu_kernel_file(enum bm_boot_target target, int raspi)
{
	if (raspi < 5)
		return NULL;
	switch (target) {
	case BM_TARGET_BM800PAD: return "bm800pad-rpi5.img";
	case BM_TARGET_BMC64:    return "bmc64-rpi5.img";
	case BM_TARGET_BMCOLECO: return "bmcoleco-rpi5.img";
	case BM_TARGET_BM2600PAD: return "bm2600pad-rpi5.img";
	case BM_TARGET_BMFBNEO:     return "bmfbneo-rpi5.img";
	case BM_TARGET_BMFBNEOFULL: return "bmfbneofull-rpi5.img";
	default:                    return "bm7800-rpi5.img";
	}
}

int bm_bootmenu_format_tryboot(enum bm_boot_target target, char *out, size_t out_size)
{
	const char *pi5_kernel;
	const char *pi5_extra = "";
	const char *cmdline;
	const char *label;
	int n;

	if (!out || out_size == 0)
		return -1;

	switch (target) {
	case BM_TARGET_BM7800:
		pi5_kernel = "bm7800-rpi5.img";
		cmdline    = "cmdline-bm7800.txt";
		label      = "BM7800 (Atari 7800 ProSystem)";
		break;
	case BM_TARGET_BM800PAD:
		pi5_kernel = "bm800pad-rpi5.img";
		cmdline    = "cmdline-bm800pad.txt";
		label      = "BM800Pad (Atari 800XL / 130XE / 5200)";
		break;
	case BM_TARGET_BMC64:
		pi5_kernel = "bmc64-rpi5.img";
		cmdline    = "cmdline-bmc64.txt";
		label      = "BMC64 (Commodore 64)";
		break;
	case BM_TARGET_BMCOLECO:
		pi5_kernel = "bmcoleco-rpi5.img";
		cmdline    = "cmdline-bmcoleco.txt";
		label      = "BMColeco (ColecoVision)";
		break;
	case BM_TARGET_BM2600PAD:
		pi5_kernel = "bm2600pad-rpi5.img";
		cmdline    = "cmdline-bm2600pad.txt";
		label      = "BM2600Pad (Atari 2600 VCS / Stella + Paddles)";
		break;
	case BM_TARGET_BMFBNEO:
		pi5_kernel = "bmfbneo-rpi5.img";
		/* Keep DTB well above BMFBNeo's image + BSS + Circle KERNEL_MAX_SIZE (256 MB). */
		pi5_extra  = "device_tree_address=0x12000000\r\n";
		cmdline    = "cmdline-bmfbneo.txt";
		label      = "BMFBNeo (FinalBurn Neo Arcade)";
		break;
	case BM_TARGET_BMFBNEOFULL:
		pi5_kernel = "bmfbneofull-rpi5.img";
		/* Keep DTB well above BMFBNeoFull's image + BSS + Circle KERNEL_MAX_SIZE (256 MB). */
		pi5_extra  = "device_tree_address=0x12000000\r\n";
		cmdline    = "cmdline-bmfbneofull.txt";
		label      = "BMFBNeoFull (FinalBurn Neo Full Romset)";
		break;
	default:
		return -1;
	}

	n = snprintf(out, out_size,
	             "# Generated by RPIMultiEmu Boot Menu (one-shot tryboot)\r\n"
	             "# Target: %s\r\n"
	             "\r\n"
	             "[pi5]\r\n"
	             "arm_64bit=1\r\n"
	             "kernel_address=0x80000\r\n"
	             "%s"
	             "kernel=%s\r\n"
	             "framebuffer_depth=32\r\n"
	             "framebuffer_ignore_alpha=1\r\n"
	             "\r\n"
	             "[all]\r\n"
	             "disable_overscan=1\r\n"
	             "sdtv_mode=16\r\n"
	             "hdmi_group=1\r\n"
	             "hdmi_mode=4\r\n"
	             "gpu_mem=64\r\n"
	             "disable_splash=1\r\n"
	             "boot_delay=0\r\n"
	             "cmdline=%s\r\n",
	             label, pi5_extra, pi5_kernel, cmdline);
	return (n > 0 && (size_t)n < out_size) ? n : -1;
}

const char *bm_c64_rom_canonical_name(enum bm_c64_rom_slot slot)
{
	switch (slot) {
	case BM_C64_ROM_KERNAL:  return "kernal";
	case BM_C64_ROM_BASIC:   return "basic";
	case BM_C64_ROM_CHARGEN: return "chargen";
	case BM_C64_ROM_D1541II: return "d1541II";
	default:                 return "";
	}
}

unsigned bm_c64_rom_expected_size(enum bm_c64_rom_slot slot)
{
	switch (slot) {
	case BM_C64_ROM_KERNAL:  return 8192u;
	case BM_C64_ROM_BASIC:   return 8192u;
	case BM_C64_ROM_CHARGEN: return 4096u;
	case BM_C64_ROM_D1541II: return 16384u;
	default:                 return 0u;
	}
}

static int str_has_suffix_ci(const char *s, const char *suffix)
{
	size_t slen = strlen(s);
	size_t suflen = strlen(suffix);
	if (slen < suflen)
		return 0;
	return strcmp(s + slen - suflen, suffix) == 0;
}

static int str_starts_with(const char *s, const char *prefix)
{
	return strncmp(s, prefix, strlen(prefix)) == 0;
}

enum bm_c64_rom_slot bm_c64_match_rom_slot(const char *filename, unsigned file_size)
{
	char lower[128];
	size_t i;

	if (!filename || filename[0] == '\0' || filename[0] == '.')
		return BM_C64_ROM_NONE;

	for (i = 0; filename[i] && i + 1 < sizeof(lower); i++)
		lower[i] = (char)tolower((unsigned char)filename[i]);
	lower[i] = '\0';

	/* Ignore text/keymap/doc files regardless of name. */
	if (str_has_suffix_ci(lower, ".txt") ||
	    str_has_suffix_ci(lower, ".vkm") ||
	    str_has_suffix_ci(lower, ".md")  ||
	    str_has_suffix_ci(lower, ".ini"))
		return BM_C64_ROM_NONE;

	if (file_size == 8192u) {
		if (strcmp(lower, "kernal") == 0 ||
		    strcmp(lower, "kernal64") == 0 ||
		    strcmp(lower, "kernal.bin") == 0 ||
		    strcmp(lower, "kernal.rom") == 0 ||
		    str_starts_with(lower, "kernal-") ||
		    str_starts_with(lower, "kernal.") ||
		    str_starts_with(lower, "kernal_") ||
		    strstr(lower, "901227") != NULL ||
		    (strstr(lower, "jiffydos") != NULL && strstr(lower, "c64") != NULL))
			return BM_C64_ROM_KERNAL;

		if (strcmp(lower, "basic") == 0 ||
		    strcmp(lower, "basic64") == 0 ||
		    strcmp(lower, "basic.bin") == 0 ||
		    strcmp(lower, "basic.rom") == 0 ||
		    str_starts_with(lower, "basic-") ||
		    str_starts_with(lower, "basic.") ||
		    str_starts_with(lower, "basic_") ||
		    strstr(lower, "901226") != NULL)
			return BM_C64_ROM_BASIC;
	}

	if (file_size == 4096u) {
		if (strcmp(lower, "chargen") == 0 ||
		    strcmp(lower, "charg64") == 0 ||
		    strcmp(lower, "chargen.bin") == 0 ||
		    strcmp(lower, "chargen.rom") == 0 ||
		    str_starts_with(lower, "chargen-") ||
		    str_starts_with(lower, "chargen.") ||
		    str_starts_with(lower, "chargen_") ||
		    str_starts_with(lower, "characters-") ||
		    str_starts_with(lower, "characters.") ||
		    str_starts_with(lower, "characters_") ||
		    strstr(lower, "901225") != NULL)
			return BM_C64_ROM_CHARGEN;
	}

	if (file_size == 16384u) {
		if (strcmp(lower, "d1541ii") == 0 ||
		    strcmp(lower, "dos1541ii") == 0 ||
		    strcmp(lower, "dos1541") == 0 ||
		    str_starts_with(lower, "d1541ii") ||
		    str_starts_with(lower, "dos1541ii") ||
		    str_starts_with(lower, "dos1541") ||
		    str_starts_with(lower, "1541-ii") ||
		    str_starts_with(lower, "1541ii") ||
		    strstr(lower, "251968") != NULL ||
		    strstr(lower, "325302") != NULL)
			return BM_C64_ROM_D1541II;
	}

	return BM_C64_ROM_NONE;
}
