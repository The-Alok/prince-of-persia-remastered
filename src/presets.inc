// SPDX-License-Identifier: GPL-3.0-or-later
// Keep the runtime options in the same variables the replay serializer reads.
// The settings writer uses the original snapshot while a preset is active.
enum game_mode active_mode = MODE_CUSTOM;
const char *const mode_names[] = {"Custom","Classic","Remastered","Adventure","Hardcore"};
static struct {
	byte copyprot, quick, penalty, enhanced, customized;
	word cheats;
	fixes_options_type fixes;
	custom_options_type options;
} configured;

void select_mode(enum game_mode mode) {
	if (active_mode == mode) return;
	if (active_mode != MODE_CUSTOM) {
		enable_copyprot = configured.copyprot;
		enable_quicksave = configured.quick;
		enable_quicksave_penalty = configured.penalty;
		cheats_enabled = configured.cheats;
		fixes_saved = configured.fixes;
		custom_saved = configured.options;
		turn_custom_options_on_off(configured.customized);
		turn_fixes_and_enhancements_on_off(configured.enhanced);
		active_mode = MODE_CUSTOM;
		apply_seqtbl_patches();
	}
	if (mode == MODE_CUSTOM || use_custom_levelset) return;
	configured.copyprot = enable_copyprot;
	configured.quick = enable_quicksave;
	configured.penalty = enable_quicksave_penalty;
	configured.cheats = cheats_enabled;
	configured.enhanced = use_fixes_and_enhancements;
	configured.customized = use_custom_options;
	configured.fixes = fixes_saved;
	configured.options = custom_saved;

	active_mode = mode;
	enable_copyprot = cheats_enabled = 0;
	enable_quicksave = mode == MODE_REMASTERED || mode == MODE_ADVENTURE;
	enable_quicksave_penalty = mode == MODE_REMASTERED && configured.penalty;
	custom_saved = custom_defaults;
	custom_saved.start_minutes_left = mode == MODE_ADVENTURE ? -1 : mode == MODE_HARDCORE ? 45 : 60;
	custom_saved.start_ticks_left = 719;
	turn_custom_options_on_off(1);

	// Only use fixes represented in the existing replay format. Preserve
	// movement distances, guard AI and the original jump and grab controls.
	fixes_saved = (fixes_options_type) {
		.fix_gate_sounds = 1,
		.fix_infinite_down_bug = 1,
		.fix_gate_drawing_bug = 1,
		.fix_bigpillar_climb = 1,
		.fix_skeleton_chomper_blood = 1,
		.fix_move_after_drink = 1,
		.fix_loose_left_of_potion = 1,
		.fix_hidden_floors_during_flashing = 1,
		.fix_quicksave_during_feather = 1,
		.enable_freeze_time_during_end_music = 1,
	};
	turn_fixes_and_enhancements_on_off(mode != MODE_CLASSIC);
	apply_seqtbl_patches();
}
