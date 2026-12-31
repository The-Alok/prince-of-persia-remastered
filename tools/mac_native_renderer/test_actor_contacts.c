/* Issue #4. Exercise the real movement scripts and room compositor. The
 * Python driver compares visible actor pixels to the same room without Kid. */
#include "common.h"
#include <assert.h>

enum scene { LEDGE, DROP, WALL, FLAT };
static int left;
static int check_motion;

static void capture(const char* tag) {
	char_type saved = Kid;
	redraw_screen(0);
	assert(memcmp(&Kid, &saved, sizeof(Kid)) == 0);
	char path[512];
	snprintf(path, sizeof(path), "%s/%s-%d-%d.png", getenv("CONTACT_DIR"), tag, left, saved.frame);
	assert(IMG_SavePNG(offscreen_surface, path) == 0);
	Char = Kid;
}

static void setup(enum scene scene) {
	free_peels();
	memset(level.fg, 0, sizeof(level.fg));
	memset(level.bg, 0, sizeof(level.bg));
	memset(level.roomlinks, 0, sizeof(level.roomlinks));
	for (int col = 0; col < 10; ++col) {
		int ahead = left ? col < 5 : col >= 5;
		if (scene == LEDGE) {
			if (ahead) level.fg[col] = tiles_1_floor;
		} else if (!ahead || scene == FLAT) {
			level.fg[col + 10] = tiles_1_floor;
		} else if (scene == WALL) {
			level.fg[col + 10] = tiles_20_wall;
		}
	}
	drawn_room = 1;
	load_room_links();
	get_room_address(1);
	Guard.direction = dir_56_none;
	is_blind_mode = have_sword = mobs_count = trobs_count = 0;
	Kid = (char_type){0};
	Kid.frame = scene;
	capture("empty");
	Kid.room = 1;
	Kid.curr_row = 1;
	Kid.y = y_land[2];
	Kid.x = left ? 132 : 137;
	Kid.direction = left ? dir_FF_left : dir_0_right;
	Kid.frame = frame_15_stand;
	Kid.alive = -1;
	Kid.charid = charid_0_kid;
	Char = Kid;
	load_fram_det_col();
}

static void pose(const char* tag) {
	load_fram_det_col();
	Kid = Char;
	printf("pose %s %d %d %d %d %d %d\n", tag, left, Kid.frame, Kid.x, Kid.y, Kid.direction, Kid.action);
	capture(tag);
	if (check_motion && uses_sands_time() && (!strcmp(tag, "stoop") ||
	    !strcmp(tag, "hop") || !strcmp(tag, "rise"))) {
		char armed[32];
		snprintf(armed, sizeof(armed), "%s-sword", tag);
		have_sword = -1;
		capture(armed);
		have_sword = 0;
	}
	if (uses_sands_time() && !left && Kid.frame >= 137 && Kid.frame <= 144) {
		have_sword = -1;
		capture(!strcmp(tag, "descend") ? "descend-sword" : "climb-sword");
		have_sword = 0;
	}
}

static void sequence(const char* tag, int steps) {
	for (int i = 0; i < steps; ++i) {
		play_seq();
		pose(tag);
	}
}

void __wrap_check_quick_op(void) {
	assert(!strcmp(graphics_pack_name, getenv("CONTACT_PACK")));
	random_seed = 2468;
	check_motion = getenv("CONTACT_MOTION") != NULL;
	for (left = 0; left < 2; ++left) {
		setup(LEDGE);
		check_jump_up();
		sequence("grab", 35);
		seqtbl_offset_char(seq_10_climb_up);
		sequence("climb", 18); // finish standing before the Down input
		control_forward = 0;
		down_pressed();
		sequence("descend", 10);

		setup(DROP);
		pose("edge");
		seqtbl_offset_char(seq_44_step_on_edge);
		sequence("step", 11);
		setup(DROP);
		Char.x = left ? 141 : 128;
		seqtbl_offset_char(seq_13_stop_run);
		sequence("stop", 9);
		setup(DROP);
		Char.x = left ? 149 : 120;
		Char.frame = frame_7_run;
		load_frame();
		run_jump();
		sequence("jump", 11);

		setup(WALL);
		Char.x = left ? 142 : 127;
		int distance = get_edge_distance();
		assert(edge_type == EDGE_TYPE_WALL && distance == 8);
		Char.x = char_dx_forward(distance);
		pose("wall");
		seqtbl_offset_char(seq_5_turn);
		sequence("turn", 9);
		setup(FLAT);
		pose("flat");
		if (check_motion) {
			seqtbl_offset_char(seq_5_turn);
			sequence("pivot", 9);
			setup(FLAT);
			seqtbl_offset_char(seq_39_safe_step_11);
			sequence("careful", 13);
			setup(FLAT);
			seqtbl_offset_char(seq_50_crouch);
			sequence("stoop", 3);
			seqtbl_offset_char(seq_79_crouch_hop);
			sequence("hop", 5);
			seqtbl_offset_char(seq_49_stand_up_from_crouch);
			sequence("rise", 11);
		}
	}
	exit(0);
}
