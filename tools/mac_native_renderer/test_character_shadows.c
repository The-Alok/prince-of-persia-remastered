// SPDX-License-Identifier: GPL-3.0-or-later
#include "common.h"
#include "pak.h"
#include <assert.h>

static void capture(const char *name, SDL_Surface *frame) {
	char path[1024];
	snprintf(path, sizeof(path), "%s/%s-%d-%s-%d.png", getenv("SHADOW_OUTPUT"),
	         graphics_pack_name, current_level, name, dynamic_character_shadows);
	assert(IMG_SavePNG(frame, path) == 0);
}

// Draw the submitted bodies alone over a sentinel colour. Use the real
// clipped, mirrored blit with shading disabled as the coverage oracle.
static SDL_Surface *body_mask(void) {
	SDL_Surface *saved = current_target_surface;
	SDL_Surface *mask = SDL_ConvertSurface(offscreen_surface, offscreen_surface->format, 0);
	assert(mask && mask->format->BytesPerPixel == 3);
	word dirty = need_drects;
	need_drects = 0;
	current_target_surface = mask;
	SDL_FillRect(mask, NULL, 0xFE01FE);
	dynamic_character_shadows = 0;
	for (int i = 0; i < midtable_count; ++i) {
		midtable_type *entry = &midtable[i];
		if (!entry->shadow_row) continue;
		assert(entry->shadow_row == 2 && entry->chtab_id != id_chtab_0_sword);
		byte peel = entry->peel;
		entry->peel = 0;
		draw_mid(i);
		entry->peel = peel;
	}
	dynamic_character_shadows = 1;
	current_target_surface = saved;
	need_drects = dirty;
	return mask;
}

static bool body_pixel(SDL_Surface *mask, int x, int y, const byte *before, const byte *after) {
	const byte *p = (byte *)mask->pixels + y * mask->pitch + x * 3;
	if (p[0] == 254 && p[1] == 1 && p[2] == 254) return false;
	assert(!memcmp(before, p, 3));
	for (int c = 0; c < 3; ++c)
		assert(after[c] <= p[c] && after[c] >= p[c] - (p[c] + 4) / 8);
	return true;
}

static int compare(const char *name, bool guard) {
	SDL_Surface *s = offscreen_surface;
	size_t size = s->h * s->pitch;
	byte *before = malloc(size);
	assert(before && s->format->BytesPerPixel == 3);
	char_type kid = Kid, enemy = Guard;
	dword seed = random_seed;
	for (int enabled = 0; enabled <= 1; ++enabled) {
		dynamic_character_shadows = enabled;
		redraw_screen(0);
		assert(!memcmp(&kid, &Kid, sizeof(Kid)) && !memcmp(&enemy, &Guard, sizeof(Guard)));
		if (!enabled) memcpy(before, s->pixels, size);
		if (name) {
			update_screen();
			capture(name, get_final_surface());
		}
	}
	assert(random_seed == seed);
	SDL_Surface *mask = body_mask();
	int count = 0, other = 0;
	int front = uses_mac_native_full() ? 246 : 252;
	for (int y = 0; y < s->h; ++y) for (int x = 0; x < s->w; ++x) {
		int index = y * s->pitch + x * 3;
		byte *a = before + index, *b = (byte *)s->pixels + index;
		if (!memcmp(a, b, 3)) continue;
		if (body_pixel(mask, x, y, a, b)) continue;
		for (int c = 0; c < 3; ++c) assert(b[c] <= a[c] && b[c] >= a[c] - (a[c]*56 + 128)/256);
		assert(y >= 224 && y < front);
		// Reject any pixel past the sloping end of the test ledge.
		if (level.fg[14] == tiles_0_empty) assert(x < 4*64 + 2*(front-y));
		if (x < 320) ++count;
		else ++other;
	}
	if (guard) assert(other > 30);
	else assert(!other);
	SDL_FreeSurface(mask);
	free(before);
	return count;
}

// Measure the footprint of a single actor without any presentation effects.
// The room is identical within each pair, including Sands floor reflections.
typedef struct { int left, right, top, bottom, shaded, loss; } shadow_bounds;

static shadow_bounds measure_cast(void) {
	SDL_Surface *s = offscreen_surface;
	size_t size = s->h * s->pitch;
	byte *clean = malloc(size);
	assert(clean && s->format->BytesPerPixel == 3);
	char_type kid = Kid, enemy = Guard;
	dword seed = random_seed;
	level_type map = level;
	dynamic_character_shadows = 0;
	redraw_screen(0);
	memcpy(clean, s->pixels, size);
	dynamic_character_shadows = 1;
	redraw_screen(0);
	assert(random_seed == seed && !memcmp(&map, &level, sizeof(map)));
	assert(!memcmp(&kid, &Kid, sizeof(Kid)) && !memcmp(&enemy, &Guard, sizeof(Guard)));
	SDL_Surface *mask = body_mask();
	shadow_bounds bounds = {.left=640, .right=-1, .top=s->h, .bottom=-1};
	for (int y = 0; y < s->h; ++y) for (int x = 0; x < s->w; ++x) {
		int i = s->pitch*y + x*3;
		byte *a = clean + i, *b = (byte *)s->pixels + i;
		if (!memcmp(a, b, 3)) continue;
		if (body_pixel(mask, x, y, a, b)) {
			// Foreground debris can hide the boots only in the right-torch case.
			if (y < 224) {
				++bounds.shaded;
				for (int c = 0; c < 3; ++c) bounds.loss += a[c] - b[c];
			}
			continue;
		}
		assert(y >= 224 && y < (uses_mac_native_full() ? 246 : 252));
		for (int c = 0; c < 3; ++c) assert(b[c] <= a[c] && b[c] >= a[c] - (a[c]*56 + 128)/256);
		bounds.left = MIN(bounds.left, x);
		bounds.right = MAX(bounds.right, x);
		bounds.top = MIN(bounds.top, y);
		bounds.bottom = MAX(bounds.bottom, y);
	}
	SDL_FreeSurface(mask);
	free(clean);
	assert(bounds.right > bounds.left);
	return bounds;
}

static void check_direction(bool guard) {
	char_type kid = Kid, enemy = Guard;
	level_type map = level;
	memset(level.fg + 10, tiles_1_floor, 10);
	if (guard) {
		Kid.room = 0;
		Guard.x = 130;
	} else {
		Guard.direction = dir_56_none;
		Kid.x = 136;
	}
	shadow_bounds plain = measure_cast();
	level.fg[14] = tiles_19_torch;
	shadow_bounds center = measure_cast();
	assert(!plain.shaded && center.shaded > 200);
	level.fg[14] = tiles_1_floor;
	level.fg[13] = tiles_19_torch;
	shadow_bounds left = measure_cast();
	level.fg[13] = tiles_1_floor;
	level.fg[15] = tiles_30_torch_with_debris;
	shadow_bounds right = measure_cast();
	level.fg[13] = tiles_19_torch;
	shadow_bounds both = measure_cast();
	printf("CAST %s %d %s contact %d..%d left %d..%d right %d..%d both %d..%d\n",
	       graphics_pack_name, current_level, guard ? "guard" : "prince", plain.left, plain.right,
	       left.left, left.right, right.left, right.right, both.left, both.right);
	printf("SHADE %s %s center %d pixels, left %d, right %d, both %d\n",
	       graphics_pack_name, guard ? "guard" : "prince", center.shaded, left.shaded, right.shaded, both.shaded);
	assert(left.shaded && right.shaded && both.shaded >= MAX(left.shaded, right.shaded));
	// A direct pass gives the strongest backlight. Combining the two
	// flanking lights must not stack their darkening.
	assert(center.loss > both.loss && both.loss >= MAX(left.loss, right.loss));
	assert(left.right > plain.right && right.left < plain.left);
	// Quantization of the soft edge changes slightly on the brighter two-torch floor.
	assert(abs(both.left - right.left) <= 2 && abs(both.right - left.right) <= 2);
	level.fg[13] = level.fg[15] = tiles_1_floor;
	level.fg[3] = tiles_19_torch;
	shadow_bounds above = measure_cast();
	assert(!above.shaded && above.left == plain.left && above.right == plain.right);
	level.fg[3] = tiles_0_empty;
	if (guard) Guard.x = 138; else Kid.x = 143;
	level.fg[14] = tiles_20_wall;
	shadow_bounds wall = measure_cast();
	level.fg[12] = tiles_19_torch;
	shadow_bounds blocked = measure_cast();
	assert(!blocked.shaded && blocked.left == wall.left && blocked.right == wall.right);

	// Column zero can display the last torch of the room to the left.
	level.fg[14] = level.fg[12] = tiles_1_floor;
	level.roomlinks[0].left = 2;
	load_room_links();
	level.fg[49] = tiles_1_floor;
	if (guard) Guard.x = 74; else Kid.x = 79;
	shadow_bounds edge = measure_cast();
	level.fg[49] = tiles_30_torch_with_debris;
	shadow_bounds linked = measure_cast();
	assert(!edge.shaded && linked.shaded && linked.right > edge.right);
	Kid = kid;
	Guard = enemy;
	level = map;
	load_room_links();
}

/* The front boot of a fighting stance is nearer the floor front than
 * the unarmed boot. Check the rendered shadow independently of SHPD. */
static void check_combat(bool guard) {
	char_type kid = Kid, enemy = Guard;
	level_type map = level;
	char_type *fighter = guard ? &Guard : &Kid;
	if (guard) Kid.room = 0;
	else Guard.direction = dir_56_none;
	fighter->x = 132;
	fighter->curr_col = 5;
	fighter->sword = sword_2_drawn;
	SDL_Surface *s = offscreen_surface;
	size_t size = s->h * s->pitch;
	byte *clean = malloc(size);
	assert(clean);
	for (int left = 0; left < 2; ++left) {
		fighter->direction = left ? dir_FF_left : dir_0_right;
		memset(level.fg + 10, tiles_1_floor, 10);
		const int poses[] = {150, 154, 158, 172};
		for (int i = 0; i < COUNT(poses); ++i) {
			fighter->frame = poses[i];
			shadow_bounds contact = measure_cast();
			int sole = guard ? 233 : (poses[i] == 172 ? 231 : 235);
			if (!guard && uses_sands_time()) sole += 3;
			assert(abs(contact.top + contact.bottom - 2 * sole) <= 1);
		}

		/* A hit inserts a splash between the body and blade. It must
		 * leave the projected blade intact and disappear on the next
		 * incremental redraw, without moving either gameplay actor. */
		level.fg[left ? 15 : 13] = tiles_19_torch;
		fighter->frame = frame_158_stand_with_sword;
		char_type before = *fighter;
		redraw_screen(0);
		assert(objtable_count == 2 && objtable[1].obj_type == 3);
		objtable_type blade = objtable[1];
		memcpy(clean, s->pixels, size);
		if (guard) guardhp_delta = -1; else hitp_delta = -1;
		redraw_screen(0);
		assert(objtable_count == 3 && objtable[1].obj_type == 5 && objtable[2].obj_type == 3);
		int dy = !guard && uses_sands_time() ? -3 : -6;
		assert(objtable[1].render_dy == dy && objtable[0].render_dy == dy);
		assert(objtable[2].id == blade.id && objtable[2].render_dx == blade.render_dx &&
		       objtable[2].render_dy == blade.render_dy);
		assert(memcmp(clean, s->pixels, size));
		assert(!memcmp(clean + 224 * s->pitch, (byte *)s->pixels + 224 * s->pitch, 22 * s->pitch));
		hitp_delta = guardhp_delta = 0;
		memset(table_counts, 0, sizeof(table_counts));
		draw_moving();
		draw_tables();
		assert(!memcmp(clean, s->pixels, size) && !memcmp(&before, fighter, sizeof(before)));
	}
	free(clean);
	Kid = kid;
	Guard = enemy;
	level = map;
}

void __wrap_check_quick_op(void) {
	setbuf(stdout, NULL);
	for (int palace = 0; palace <= 1; ++palace) {
		free_peels();
		load_lev_spr(palace ? 4 : 1);
		memset(level.fg, 0, sizeof(level.fg));
		memset(level.bg, 0, sizeof(level.bg));
		memset(level.roomlinks, 0, sizeof(level.roomlinks));
		memset(level.fg + 10, tiles_1_floor, 10);
		memset(level.fg + 20, tiles_20_wall, 10);
		level.fg[12] = level.fg[16] = tiles_19_torch;
		drawn_room = 1;
		load_room_links();
		get_room_address(1);
		is_blind_mode = mobs_count = trobs_count = hitp_delta = guardhp_delta = 0;
		Kid = (char_type){.room=1, .x=112, .y=y_land[2], .curr_row=1, .curr_col=3,
		                  .frame=15, .direction=dir_0_right, .alive=-1};
		Guard = (char_type){.room=1, .x=147, .y=y_land[2], .curr_row=1, .curr_col=6,
		                    .frame=158, .direction=dir_FF_left, .alive=-1, .charid=charid_2_guard};
		if (uses_mac_native_full()) {
			check_combat(false);
			check_combat(true);
			puts("PASS: combat contact, hit splash, blade shadow and recovery in both directions");
		}
		check_direction(false);
		int standing = compare("standing", true);
		assert(standing > 30);
		Kid.frame = 109;
		assert(compare("crouch", true) > 30);
		Guard.direction = dir_56_none;
		Kid.frame = 42;
		Kid.action = actions_3_in_midair;
		Kid.y -= 22;
		int jump = compare("jump", false);
		assert(jump > 0 && jump < standing);
		Kid.y = y_land[2];
		Kid.frame = 91;
		Kid.action = actions_6_hang_straight;
		assert(!compare(NULL, false));
		Kid.frame = 138;
		Kid.action = actions_2_hang_climb;
		assert(!compare(NULL, false));
		Kid.frame = 106;
		Kid.action = actions_4_in_freefall;
		memset(level.fg + 10, 0, 10);
		assert(!compare(NULL, false));
		memset(level.fg + 10, tiles_1_floor, 10);
		Kid.action = actions_0_stand;
		Kid.frame = 15;
		Kid.direction = dir_FF_left;
		assert(compare(NULL, false) > 30);
		memset(level.fg + 14, 0, 6);
		memset(level.fg + 24, 0, 6);
		Kid.x = 114;
		assert(compare("ledge", false) > 30);
		memset(level.fg + 14, tiles_1_floor, 6);
		memset(level.fg + 24, tiles_20_wall, 6);
		for (int step = 0; step < 18; ++step) {
			Kid.x = 108 + step * 2;
			Kid.frame = 1 + step % 12;
			loadkid();
			load_fram_det_col();
			savekid();
			if (step == 0) redraw_screen(0);
			memset(table_counts, 0, sizeof(table_counts));
			draw_moving();
			draw_tables();
			SDL_Surface *s = offscreen_surface;
			size_t size = s->pitch * s->h;
			byte *moving = malloc(size);
			assert(moving);
			memcpy(moving, s->pixels, size);
			redraw_screen(0);
			assert(!memcmp(moving, s->pixels, size));
			free(moving);
			if (step == 6) {
				update_screen();
				capture("running", get_final_surface());
				dynamic_character_shadows = 0;
				redraw_screen(0);
				update_screen();
				capture("running", get_final_surface());
				dynamic_character_shadows = 1;
				redraw_screen(0);
			}
		}
		// Match room entry for indexed guards. Some packs start with placeholder greys 1..10.
		word color = curr_guard_color;
		if (guard_palettes) curr_guard_color = 1;
		Guard.direction = dir_FF_left;
		check_direction(true);
		curr_guard_color = color;
		printf("PASS: %s level %d, standing %d pixels, jump %d, guard, ledges and 18 redraws\n",
		       graphics_pack_name, current_level, standing, jump);
	}
	exit(0);
}
