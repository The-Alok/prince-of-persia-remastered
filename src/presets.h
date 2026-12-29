// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef PPR_PRESETS_H
#define PPR_PRESETS_H
// Stable on-disk IDs. Existing saves use the player's configured options.
enum game_mode { MODE_CUSTOM, MODE_CLASSIC, MODE_REMASTERED, MODE_ADVENTURE, MODE_HARDCORE, MODE_COUNT };
extern enum game_mode active_mode;
extern const char *const mode_names[MODE_COUNT];
void select_mode(enum game_mode mode);
void save_level_entry(void);
#endif
