/*
 * gamecfg.h - Per-game configuration persistence (/fbneofullpad/configs/<romname>.cfg)
 * for FBNeoFullPad in RPIMultiEmu.
 *
 * Each game can have its own settings file in SD:/fbneofullpad/configs/<romname>.cfg.
 * If no file exists for a game, it inherits global defaults from
 * SD:/fbneofullpad.cfg (and cmdline-fbneofullpad.txt). Partial files (e.g.
 * warlords.cfg setting only paddle_range=wide) override only the listed keys.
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

#ifndef FBNEOFULLPAD_GAMECFG_H_
#define FBNEOFULLPAD_GAMECFG_H_

#include "bmfbneo.h"
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FBNEOFULLPAD_ROOT_DIR    "/fbneofullpad"
#define FBNEOFULLPAD_GAMECFG_DIR "/fbneofullpad/configs"

/* Bitmask of fields overridden by a per-game config file */
#define BMFBP_OVR_TATE          (1u << 0)
#define BMFBP_OVR_NEOGEO        (1u << 1)
#define BMFBP_OVR_DIAG          (1u << 2)
#define BMFBP_OVR_ANALOG_SPEED  (1u << 3)
#define BMFBP_OVR_SWAP_PORTS    (1u << 4)
#define BMFBP_OVR_JOY1          (1u << 5)
#define BMFBP_OVR_JOY2          (1u << 6)
#define BMFBP_OVR_PADDLE_ROUTE  (1u << 7)
#define BMFBP_OVR_PADDLE_RANGE  (1u << 8)
#define BMFBP_OVR_PADDLE_INVERT (1u << 9)
#define BMFBP_OVR_SCREEN_SCALE  (1u << 10)

/* Shared value parsers/formatters (used by both global and per-game config) */
int fbneofullpad_parse_joy_mode(const char *v);
const char *fbneofullpad_joy_mode_str(int mode);
int fbneofullpad_parse_paddle_route(const char *v);
const char *fbneofullpad_paddle_route_str(int r);
int fbneofullpad_parse_paddle_range(const char *v);
const char *fbneofullpad_paddle_range_str(int r);
int fbneofullpad_parse_screen_scale(const char *v);

/* Ensures /fbneofullpad/configs exists on the SD card. When newly created on an
 * existing SD card, seeds /fbneofullpad/configs/warlords.cfg (paddle_range=wide)
 * and /fbneofullpad/configs/README.txt once without overwriting user edits. */
void fbneofullpad_gamecfg_init_dir(void);

/* Formats "/fbneofullpad/configs/<sanitized_rom_name>.cfg" into out. Returns 1 on success. */
int fbneofullpad_gamecfg_path(const char *rom_name, char *out, size_t out_len);

/* Returns 1 if a per-game config file exists for rom_name, else 0. */
int fbneofullpad_gamecfg_exists(const char *rom_name);

/* Copies global_cfg into out_cfg, then overlays any keys found in
 * /fbneofullpad/configs/<rom_name>.cfg. Sets *out_override_mask (if non-NULL)
 * to the bitmask of overridden fields. Returns 1 if a per-game file was loaded,
 * 0 if no file exists (out_cfg equals global_cfg). */
int fbneofullpad_gamecfg_load(const char *rom_name,
                              const struct fbneofullpad_config *global_cfg,
                              struct fbneofullpad_config *out_cfg,
                              unsigned *out_override_mask);

/* Writes all per-game fields from cfg to /fbneofullpad/configs/<rom_name>.cfg.
 * Returns 1 on success, 0 on failure. */
int fbneofullpad_gamecfg_save(const char *rom_name,
                              const struct fbneofullpad_config *cfg);

/* Deletes /fbneofullpad/configs/<rom_name>.cfg if it exists.
 * Returns 1 if removed (or already absent), 0 on error. */
int fbneofullpad_gamecfg_delete(const char *rom_name);

#ifdef __cplusplus
}
#endif

#endif /* FBNEOFULLPAD_GAMECFG_H_ */
