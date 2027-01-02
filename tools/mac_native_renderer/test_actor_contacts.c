/* Issues #4 and #7. Exercise the real movement scripts and room compositor.
 * The Python driver compares visible actor pixels to an empty room. */
#include "common.h"
#include <assert.h>

enum scene { LEDGE, DROP, WALL, FLAT, GAP };
static int left;
static int check_motion;

static void capture_frame(const char* tag, int frame) {
	char_type saved = Kid;
	redraw_screen(0);
	assert(memcmp(&Kid, &saved, sizeof(Kid)) == 0);
	char path[512];
	snprintf(path, sizeof(path), "%s/%s-%d-%d.png", getenv("CONTACT_DIR"), tag, left, frame);
	assert(IMG_SavePNG(offscreen_surface, path) == 0);
	Char = Kid;
}

static void capture(const char* tag) {
	capture_frame(tag, Kid.frame);
}

static void setup(enum scene scene) {
	free_peels();
	memset(level.fg, 0, sizeof(level.fg));
	memset(level.bg, 0, sizeof(level.bg));
	memset(level.roomlinks, 0, sizeof(level.roomlinks));
	for (int col = 0; col < 10; ++col) {
		int ahead = left ? col < 5 : col >= 5;
		if (scene == GAP) {
			level.fg[col + (ahead ? 0 : 10)] = tiles_1_floor;
		} else if (scene == LEDGE) {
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
	if (uses_sands_time() && Kid.frame >= 137 && Kid.frame <= 144) {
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

/* Issue #7. Compare each stance against the same empty room, including
 * the guard's wider stance and the last pose of an ordinary collapse. */
static void check_ground(void) {
	const int frames[] = {158, 166, 185};
	setup(FLAT);
	memset(level.fg, tiles_1_floor, 30);
	Kid.room = 0;
	capture_frame("bare", 0);
	for (int row = 0; row < 3; ++row) {
		char tag[32];
		snprintf(tag, sizeof(tag), "floor%d", row);
		Kid.curr_row = row;
		Kid.y = y_land[row + 1];
		Kid.room = 1;
		Kid.frame = frame_15_stand;
		capture(tag);
		Kid.room = 0;
		for (int i = 0; i < COUNT(frames); ++i) {
			Guard = (char_type){.room=1, .x=135, .y=y_land[row + 1], .curr_row=row,
				.curr_col=5, .frame=frames[i], .direction=Kid.direction, .charid=charid_2_guard,
				.alive=frames[i] == frame_185_dead ? 1 : -1};
			char_type saved = Guard;
			capture_frame(tag, Guard.frame);
			assert(!memcmp(&Guard, &saved, sizeof(Guard)));
		}
		Guard.direction = dir_56_none;
	}
}

/* Playtest rooms. Exercise the actual transition through the airborne
 * descent and immediate release, before the normal swinging hang. */
static void sands_room(int number, int room, int row, int x) {
	free_peels();
	load_lev_spr(number);
	load_level();
	drawn_room = room;
	load_room_links();
	get_room_address(room);
	mobs_count = trobs_count = 0;
	Guard.direction = dir_56_none;
	Kid = (char_type){.room=room, .curr_row=row, .x=x, .y=y_land[row+1],
	                  .frame=frame_15_stand, .direction=dir_FF_left, .alive=-1};
	Char = Kid;
	load_fram_det_col();
	Kid = Char;
}

static void check_sands_descent(void) {
	left = 1;
	is_validate_mode = 1;
	have_sword = -1;
	sands_room(2, 20, 1, 144);
	assert((curr_room_tiles[25]&31) == tiles_3_pillar && (curr_room_tiles[26]&31) == tiles_2_spike);
	Kid.room = 0;
	capture_frame("pillar", 0);
	Kid.room = drawn_room;
	Char = Kid;
	control_forward = 0;
	down_pressed();
	const int frames[] = {148,145,144,143,142,141,140,138,136,91,81,82,83,84,85,15};
	SDL_Surface *s = offscreen_surface;
	size_t size = s->pitch * s->h;
	byte *moving = malloc(size);
	assert(moving);
	for (int i=0; i<COUNT(frames); ++i) {
		if (i==10) hang_fall();
		play_seq();
		load_fram_det_col();
		Kid = Char;
		assert(Kid.frame == frames[i]);
		memset(table_counts, 0, sizeof(table_counts));
		draw_moving();
		draw_tables();
		memcpy(moving, s->pixels, size);
		capture("pillar");
		assert(!memcmp(moving, s->pixels, size));
	}
	free(moving);

	sands_room(3, 18, 0, 76);
	assert((curr_room_tiles[0]&31) == tiles_0_empty && (curr_room_tiles[1]&31) == tiles_19_torch);
	Kid.room = 0;
	capture_frame("slope", 0);
	Kid.room = drawn_room;
	capture("slope");
	have_sword = 0;
	capture("bare-hand");

	/* Level 3, room 14 has a single floor between two gaps. Walk to
	 * the right stop with the actual safe-step script, then turn. */
	sands_room(3, 14, 0, 140);
	assert((curr_room_tiles[5]&31) == tiles_1_floor && !(curr_room_tiles[6]&31));
	Kid.room = 0;
	capture_frame("narrow", 0);
	Kid.room = drawn_room;
	Kid.direction = dir_0_right;
	have_sword = -1;
	Char = Kid;
	load_fram_det_col();
	seqtbl_offset_char(seq_39_safe_step_11);
	for (int i=0; i<13; ++i) {
		play_seq();
		load_fram_det_col();
		Kid = Char;
		capture("narrow");
	}
	assert(Kid.x == 151 && Kid.frame == frame_15_stand);
	seqtbl_offset_char(seq_5_turn);
	for (int i=0; i<9; ++i) {
		play_seq();
		load_fram_det_col();
		Kid = Char;
		capture("narrow-turn");
	}
}

void __wrap_check_quick_op(void) {
	assert(!strcmp(graphics_pack_name, getenv("CONTACT_PACK")));
	random_seed = 2468;
	check_motion = getenv("CONTACT_MOTION") != NULL;
	dynamic_character_shadows = 0;
	for (left = 0; left < 2; ++left) {
		check_ground();
		setup(GAP);
		check_jump_up();
		sequence("gap", 14);
		setup(FLAT);
		seqtbl_offset_char(seq_28_jump_up_with_nothing_above);
		sequence("up", 24);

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
	if (uses_sands_time()) check_sands_descent();
	exit(0);
}
