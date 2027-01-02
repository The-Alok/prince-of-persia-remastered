/* Link this test-only wrapper with the game's object files and
 * -Wl,--wrap=draw_tables -Wl,--wrap=draw_native_image_physical_blit.
 * Run from the project root with SDL's dummy drivers
 * and arguments "megahit 1 mute". It exits after the level assets load.
 * No test hooks are included in the normal game executable.
 */
#include "common.h"
#include "pak.h"
#include <assert.h>
#include "test_native_lifecycle.inc"

void __real_draw_tables(void);
void check_interactive_floors(const char* output);
void check_animated_architecture(const char* output);
void check_palace_walls(const char* output);
void check_native_props(const char* output);
void check_sands_torches(const char* output);
void check_sands_hanging_torches(const char* output);
void check_native_cutscenes(const char* output);
void check_sands_cutscenes(const char* output);
void check_native_ui(const char* output);
void check_native_combat(const char* output);
void check_sands_combat(const char* output);
void check_native_world(const char* output);
extern byte tile_left;
extern byte modifier_left;
extern short draw_main_y;
extern short drawn_row, drawn_col;
static int tested;
static int checking_actor, expected_actor_x, expected_actor_y, actor_draws;

void __wrap_show_dialog(const char* message) {
	fprintf(stderr, "Renderer test encountered a dialog: %s\n", message);
	abort();
}

static Uint32 read_rgb(SDL_Surface* surface, int x, int y) {
	Uint32 pixel = 0;
	memcpy(&pixel, (byte*)surface->pixels + y * surface->pitch +
	       x * surface->format->BytesPerPixel, surface->format->BytesPerPixel);
	Uint8 r, g, b;
	SDL_GetRGB(pixel, surface->format, &r, &g, &b);
	return (r << 16) | (g << 8) | b;
}

static void check_mask_edge(midtable_type* overlay, image_type* mask, image_type* base,
                            short mx, short my, short bx, short by, int first_row, int width) {
	const Uint32 background = 0xAA11CC;
	current_target_surface = offscreen_surface;
	set_clip_rect(&rect_top);
	SDL_FillRect(offscreen_surface, NULL, SDL_MapRGB(offscreen_surface->format, 0xAA, 0x11, 0xCC));
	SDL_Rect before, after;
	SDL_GetClipRect(offscreen_surface, &before);
	draw_mid(0);
	SDL_GetClipRect(offscreen_surface, &after);
	assert(memcmp(&before, &after, sizeof(before)) == 0);
	int x = overlay->physical_x + mask->w;
	for (int y = 0; y < mask->h; ++y) {
		for (int i = 0; i < width; ++i) {
			assert(read_rgb(offscreen_surface, x + i, overlay->physical_y + y) ==
			       (y < first_row ? background : read_rgb(base, mask->w + bx - mx + i, y + by - my)));
		}
		assert(read_rgb(offscreen_surface, x + width, overlay->physical_y + y) == background);
	}
}

void __real_draw_native_image_physical_blit(image_type*, int, int, int);
void __wrap_draw_native_image_physical_blit(image_type* image, int x, int y, int blit) {
	if (checking_actor) {
		assert(x == expected_actor_x);
		assert(y == expected_actor_y);
		++actor_draws;
		return;
	}
	__real_draw_native_image_physical_blit(image, x, y, blit);
}

static void check_actor_placement(void) {
	Kid.charid = charid_0_kid;
	Kid.x = 114;
	Kid.y = 55;
	for (int facing = 0; facing < 2; ++facing) {
		for (int step = 0; step < 20; ++step) {
			int frame = step < 5 ? 102 + step : 130 + step;
			memset(table_counts, 0, sizeof(table_counts));
			Kid.frame = frame;
			Kid.direction = facing ? dir_FF_left : dir_0_right;
			char_type saved_kid = Kid;
			loadkid();
			load_frame_to_obj();
			image_type* body = get_image(id_chtab_2_kid, obj_id);
			short ox, oy;
			assert(get_native_image_origin(body, &ox, &oy));
			expected_actor_x = calc_screen_x_coord(obj_x) * 2 -
			                   (facing ? ox : body->w - 1 - ox);
			expected_actor_y = obj_y * 2 - oy - (frame >= 141 && frame <= 144 ? 6 : 0);
			sbyte xh, xl;
			x_to_xh_and_xl(obj_x, &xh, &xl);
			assert(add_midtable(id_chtab_2_kid, obj_id + 1, xh, xl,
			                   obj_y, blitters_10h_transp, 0));
			checking_actor = 1;
			draw_mid(0);
			checking_actor = 0;
			assert(memcmp(&Kid, &saved_kid, sizeof(Kid)) == 0);
		}
	}
	assert(actor_draws == 40);
	puts("PASS: 40 climb/fall actor placements; mirrored origins and Kid state preserved");
}

static void check_climb_masks(void) {
	const int previous_row = drawn_row, previous_kid_row = Kid.curr_row;
	const byte tiles[] = {tiles_1_floor, tiles_3_pillar, tiles_5_stuck, tiles_19_torch};
	int cases = 0;
	draw_mode = 0;
	reset_obj_clip();
	for (int row = 0; row < 3; ++row) {
		for (int facing = 0; facing < 2; ++facing) {
			for (unsigned t = 0; t < sizeof(tiles); ++t) {
				for (int frame = 137; frame <= 144; ++frame) {
					memset(table_counts, 0, sizeof(table_counts));
					clear_tile_wipes();
					Kid.frame = frame;
					Kid.direction = facing ? dir_FF_left : dir_0_right;
					curr_tile = tiles[t];
					curr_modifier = 0;
					tile_left = tiles_0_empty;
					draw_xh = 12;
					draw_main_y = row * 63 + 62;
					drawn_row = row;
					/* The tested tile is the actual grip, one row above
					 * the Prince until he pulls up on frame 141. */
					Kid.curr_row = row + (frame < 141);
					redraw_frames_floor_overlay[3] = 1;
					redraw_needed(3);
					assert(midtable_count == 2);
					midtable_type* overlay = &midtable[0];
					assert(overlay->use_physical);
					assert(overlay->id == 0x14 + frame - 137 - 1);
					image_type* mask = get_image(id_chtab_6_environment, overlay->id);
					image_type* base = get_image(id_chtab_6_environment, 0x29 - 1);
					short mx, my, bx, by;
					assert(get_native_image_origin(mask, &mx, &my));
					assert(get_native_image_origin(base, &bx, &by));
					int pressed = curr_tile == tiles_5_stuck;
					int base_x = 192 - bx;
					int base_y = (draw_main_y - 3 + pressed) * 2 - by;
					assert(overlay->physical_x == base_x + bx - mx);
					assert(overlay->physical_y == base_y + by - my);
					/* The front lip retains its independent baseline. */
					short fx, fy;
					assert(get_native_image_origin(get_image(id_chtab_6_environment,
					       midtable[1].id), &fx, &fy));
					assert(midtable[1].physical_y == draw_main_y * 2 - fy);
					/* First untouched physical column from the exposed edge.
					 * Zero extra width also tests the unmodified masks. */
					static const int sands_end[] = {39,35,36,40,48,43,27,27};
					static const int mac_end[] = {36,35,34,34,42,39,26,24};
					const int sands_right = uses_sands_time() && !facing;
					int end = (sands_right ? sands_end : mac_end)[frame-137];
					int first = frame == 138 ? 4 : 0;
					if (!facing && frame == 137) {
						first = sands_right ? 7 : 8;
						if (!sands_right) end = 37;
					}
					if (sands_right && frame == 138) first = 9;
					if (!facing && !sands_right && frame == 139) first = 6;
					check_mask_edge(overlay, mask, base, mx, my, bx, by, first, end - mask->w);
					++cases;
				}
			}
		}
	}
	drawn_row = previous_row;
	Kid.curr_row = previous_kid_row;
	printf("PASS: %d climb overlay cases (8 frames, 4 tile types, 3 rows, both directions)\n", cases);
	puts("PASS: 192 mask-edge renders; elbow pixels, floor texture and clip bounds preserved");
}

static void capture_pose(int frame, const char* folder, int fresh_room) {
	if (fresh_room) {
		free_peels();
		memset(level.fg, 0, sizeof(level.fg));
		memset(level.bg, 0, sizeof(level.bg));
		memset(level.roomlinks, 0, sizeof(level.roomlinks));
		for (int col = 3; col < 10; ++col) level.fg[col] = tiles_1_floor;
		level.fg[13] = tiles_3_pillar;
		level.fg[23] = tiles_3_pillar;
		drawn_room = 1;
		load_room_links();
		get_room_address(1);
	}
	Kid.room = 1;
	Kid.curr_row = frame < 141 ? 1 : 0;
	Kid.x = frame < 141 ? 109 : 114;
	Kid.y = y_land[Kid.curr_row + 1];
	Kid.frame = frame;
	Kid.direction = dir_0_right;
	Kid.action = actions_1_run_jump;
	Kid.charid = charid_0_kid;
	Kid.alive = -1;
	Kid.sword = sword_0_sheathed;
	Guard.direction = dir_56_none;
	is_blind_mode = 0;
	need_drects = 0;
	if (fresh_room) {
		current_target_surface = offscreen_surface;
		draw_rect(&rect_top, color_0_black);
		redraw_room();
		__real_draw_tables();
	}
	memset(table_counts, 0, sizeof(table_counts));
	draw_moving();
	__real_draw_tables();
	if ((frame == 138 || frame == 144) && level.fg[3] == tiles_1_floor) {
		image_type* base = get_image(id_chtab_6_environment, 0x29 - 1);
		int x = frame == 138 ? 226 : 215;
		int top = frame == 138 ? 107 : 112;
		int bottom = frame == 138 ? 109 : 112;
		if (frame == 138 && uses_sands_time()) {
			for (int y = top; y <= bottom; ++y)
				assert(read_rgb(offscreen_surface, x, y) != read_rgb(base, x - 192, y - 94));
			top = 112;
			bottom = 114;
		}
		for (int y = top; y <= bottom; ++y) {
			assert(read_rgb(offscreen_surface, x, y) == read_rgb(base, x - 192, y - 94));
		}
	}
	if (folder) {
		char path[1024];
		snprintf(path, sizeof(path), "%s/climb-frame-%d.png", folder, frame);
		assert(IMG_SavePNG(offscreen_surface, path) == 0);
		printf("Saved %s\n", path);
	}
}

static void probe_location(int i, int* x, int* y) {
	if (i < 15) { *x = 225; *y = 105 + i; }
	else if (i < 22) { *x = 233; *y = 108 + i - 15; }
	else if (i < 25) { *x = 226; *y = 107 + i - 22; }
	else { *x = 215; *y = 112; }
}

static void check_sequence(const char* folder) {
	/* Record clean renders where the outlines escaped.
	 * Then advance without resetting the room, exercising the real peel
	 * restore and dirty redraw paths through the finish of the climb. */
	Uint32 expected[15][26];
	for (int frame = 135; frame <= 149; ++frame) {
		capture_pose(frame, folder, 1);
		for (int i = 0; i < 26; ++i) {
			int x, y;
			probe_location(i, &x, &y);
			expected[frame - 135][i] = read_rgb(offscreen_surface, x, y);
		}
	}
	for (int frame = 135; frame <= 149; ++frame) {
		capture_pose(frame, NULL, frame == 135);
		if (frame >= 137 && frame <= 146) {
			for (int i = 0; i < 26; ++i) {
				int x, y;
				probe_location(i, &x, &y);
				assert(read_rgb(offscreen_surface, x, y) == expected[frame - 135][i]);
			}
		}
	}
	puts("PASS: consecutive climb frames 137..146 match clean renders at all four outline probes");
}

/* A plain-stone overlay would erase special floor artwork. Compare
 * the exposed surface and lip with the same room before the actor. */
static void check_special_ledges(void) {
	const byte tiles[] = {tiles_2_spike, tiles_4_gate, tiles_6_closer, tiles_7_doortop_with_floor,
	                      tiles_11_loose, tiles_15_opener, tiles_30_torch_with_debris};
	short saved_sword = have_sword;
	int cases = 0;
	for (unsigned t = 0; t < COUNT(tiles); ++t) {
		free_peels();
		memset(level.fg, 0, sizeof(level.fg));
		memset(level.bg, 0, sizeof(level.bg));
		for (int col = 3; col < 10; ++col) level.fg[col] = tiles_1_floor;
		level.fg[3] = tiles[t];
		if (tiles[t] == tiles_11_loose) level.bg[3] = 1; // shaking, not resolved to a static floor
		load_room_links();
		get_room_address(1);
		redraw_room();
		__real_draw_tables();
		SDL_Surface* empty = SDL_ConvertSurface(offscreen_surface, offscreen_surface->format, 0);
		assert(empty);
		for (int owned = 0; owned <= (uses_sands_time() ? 1 : 0); ++owned) {
			have_sword = -owned;
			for (int frame = 137; frame <= 144; ++frame) {
				Kid.curr_col = 3;
				capture_pose(frame, NULL, 0);
				/* Shaking front 273 has transparent air on the last
				 * row at x=193..233. The leg must still show there. */
				int bottom = tiles[t] == tiles_11_loose ? 125 : 126;
				for (int y = 115; y < bottom; ++y) for (int x = 213; x < 217; ++x)
					assert(read_rgb(empty, x, y) == read_rgb(offscreen_surface, x, y));
				if (tiles[t] == tiles_11_loose && frame == 140)
					assert(read_rgb(empty, 222, 125) != read_rgb(offscreen_surface, 222, 125));
				if (frame == 141) {
					int torso = 0;
					for (int y = 82; y < 98; ++y) for (int x = 224; x < 258; ++x)
						torso += read_rgb(empty, x, y) != read_rgb(offscreen_surface, x, y);
					assert(torso > 0);
				}
				++cases;
			}
		}
		SDL_FreeSurface(empty);
	}
	have_sword = saved_sword;
	printf("PASS: %d special ledge poses preserve the surface and front\n", cases);
}

static void capture_fall(int frame, const char* folder, int fresh_room) {
	static const byte xs[] = {102, 100, 101, 101, 102};
	static const byte ys[] = {58, 64, 73, 85, 100};
	if (fresh_room) {
		free_peels();
		memset(level.fg, 0, sizeof(level.fg));
		memset(level.bg, 0, sizeof(level.bg));
		memset(level.roomlinks, 0, sizeof(level.roomlinks));
		for (int col = 3; col < 10; ++col) level.fg[col] = tiles_1_floor;
		level.fg[13] = level.fg[23] = tiles_3_pillar;
		drawn_room = 1;
		load_room_links();
		get_room_address(1);
	}
	Kid.room = 1;
	Kid.curr_row = 1;
	Kid.x = xs[frame - 102];
	Kid.y = ys[frame - 102];
	Kid.frame = frame;
	Kid.direction = dir_FF_left;
	Kid.action = frame == 106 ? actions_4_in_freefall : actions_3_in_midair;
	Kid.charid = charid_0_kid;
	Kid.alive = -1;
	Kid.sword = sword_0_sheathed;
	Guard.direction = dir_56_none;
	is_blind_mode = 0;
	need_drects = 0;
	if (fresh_room) {
		current_target_surface = offscreen_surface;
		draw_rect(&rect_top, color_0_black);
		redraw_room();
		__real_draw_tables();
	}
	memset(table_counts, 0, sizeof(table_counts));
	draw_moving();
	if (frame == 104) {
		int actor = -1, floor = -1;
		for (int i = 0; i < midtable_count; ++i) {
			if (midtable[i].chtab_id == id_chtab_2_kid) actor = i;
			if (midtable[i].chtab_id == id_chtab_6_environment && midtable[i].id == 0x29 - 1 &&
			    midtable[i].use_physical && midtable[i].physical_x == 192 && midtable[i].physical_y == 94) floor = i;
		}
		assert(actor >= 0 && floor > actor);
	}
	__real_draw_tables();
	if (frame == 104) {
		image_type* base = get_image(id_chtab_6_environment, 0x29 - 1);
		assert(read_rgb(offscreen_surface, 236, 114) == read_rgb(base, 44, 20));
	}
	if (folder) {
		char path[1024];
		snprintf(path, sizeof(path), "%s/fall-frame-%d.png", folder, frame);
		assert(IMG_SavePNG(offscreen_surface, path) == 0);
	}
}

static void check_airborne_overlay(void) {
	const byte tiles[] = {tiles_1_floor, tiles_3_pillar, tiles_5_stuck,
	                      tiles_6_closer, tiles_11_loose, tiles_15_opener, tiles_19_torch};
	int cases = 0;
	for (int facing = 0; facing < 2; ++facing) {
		for (int row = 0; row < 3; ++row) {
			for (unsigned t = 0; t < sizeof(tiles); ++t) {
				clear_tile_wipes();
				memset(table_counts, 0, sizeof(table_counts));
				reset_obj_clip();
				Kid.frame = 104;
				Kid.direction = facing ? dir_FF_left : dir_0_right;
				curr_tile = tiles[t];
				curr_modifier = 0;
				tile_left = tiles_0_empty;
				modifier_left = 0;
				drawn_row = row;
				drawn_col = 3;
				draw_xh = 12;
				draw_main_y = row * 63 + 62;
				redraw_frames2[row * 10 + 3] = 1;
				redraw_needed(row * 10 + 3);
				assert(midtable_count >= 2);
				assert(backtable_count == 0 && foretable_count == 0);
				for (int i = 0; i < midtable_count; ++i) assert(midtable[i].use_physical);
				++cases;
			}
		}
	}
	/* Preserve draw_other_overlay()'s special redraw of a previous-cell actor. */
	capture_fall(102, NULL, 1);
	clear_tile_wipes();
	memset(table_counts, 0, sizeof(table_counts));
	drawn_row = 0;
	drawn_col = 4;
	draw_xh = 16;
	draw_main_y = 62;
	curr_tile = tile_left = tiles_1_floor;
	curr_modifier = modifier_left = 0;
	objtable_count = 1;
	memset(&objtable[0], 0, sizeof(objtable[0]));
	objtable[0].tilepos = 3;
	objtable[0].chtab_id = id_chtab_2_kid;
	objtable[0].id = 114;
	redraw_frames2[4] = 1;
	redraw_needed(4);
	assert(midtable_count >= 3 && backtable_count >= 2 && foretable_count == 0);
	assert(midtable[midtable_count - 1].chtab_id == id_chtab_2_kid);
	/* Continuous floor has no exposed-neighbor overlay. */
	clear_tile_wipes();
	memset(table_counts, 0, sizeof(table_counts));
	drawn_col = 5;
	draw_xh = 20;
	redraw_frames2[5] = 1;
	redraw_needed(5);
	assert(midtable_count == 0 && backtable_count == 0 && foretable_count == 0);
	printf("PASS: %d airborne overlay cases plus exposed-neighbor actor ordering\n", cases);
}

/* Background cracks must survive redraws without covering an airborne actor.
 * Compare the real moving compositor with an independent background + actor
 * composition in an otherwise empty shaft. Both facings and all three native
 * crack modifiers cross each row; peels are restored between consecutive poses. */
static void check_background_cracks(const char *folder) {
    int cases=0, overlaps=0;
    for (int mod=1;mod<=4;mod++) for (int facing=0;facing<2;facing++) {
        int actor_x=112, room=1;
        free_peels();
        if(mod==4) { /* Actual Level 1 room 1 right-hand shaft from the reported scene. */
            load_level();actor_x=156;room=1;
        } else {
            memset(level.fg,0,sizeof(level.fg));memset(level.bg,mod,sizeof(level.bg));
            memset(level.roomlinks,0,sizeof(level.roomlinks));
        }
        drawn_room=room;load_room_links();get_room_address(room);
        mobs_count=trobs_count=0;Guard.direction=dir_56_none;
        current_target_surface=offscreen_surface;draw_rect(&rect_top,color_0_black);
        redraw_room();__real_draw_tables();
        for (int row=0;row<(mod==4?1:3);row++) for (int step=0;step<5;step++) {
            current_target_surface=offscreen_surface;restore_peels();
            clear_tile_wipes();memset(table_counts,0,sizeof(table_counts));reset_obj_clip();
            Kid=(char_type){0};Kid.room=room;Kid.curr_row=mod==4?2:row;Kid.x=actor_x;
            Kid.y=Kid.curr_row*63+18+step*10;Kid.frame=106;Kid.charid=charid_0_kid;
            Kid.action=actions_4_in_freefall;Kid.direction=facing?dir_FF_left:dir_0_right;
            Kid.alive=-1;Kid.sword=sword_0_sheathed;
            char_type before=Kid;dword seed=random_seed;
            SDL_Surface *background=SDL_ConvertSurface(offscreen_surface,offscreen_surface->format,0);assert(background);
            draw_moving();
            SDL_Surface *expected=SDL_ConvertSurface(background,background->format,0);assert(expected);
            current_target_surface=expected;set_clip_rect(&rect_top);
            int actors=0;
            for(int i=0;i<midtable_count;i++) if(midtable[i].chtab_id==id_chtab_2_kid) {
                byte peel=midtable[i].peel;midtable[i].peel=0;draw_mid(i);midtable[i].peel=peel;actors++;
            }
            assert(actors==1);__real_draw_tables();
            int different=0;
            for(int y=0;y<384;y++)for(int x=0;x<640;x++) {
                /* In the real room compare the open shaft, leaving its solid
                 * upper wall and floor occluders to the retained fall tests. */
                if(mod==4&&(x<384||x>=512||y<252||y>=368))continue;
                Uint32 want=read_rgb(expected,x,y), base=read_rgb(background,x,y);
                if(want!=base && base!=0)overlaps++;
                if(read_rgb(offscreen_surface,x,y)!=want)different++;
            }
            if(different)fprintf(stderr,"CRACK OVERLAY mod%d facing%d row%d step%d: %d wrong pixels\n",mod,facing,row,step,different);
            if(folder&&(mod==1||mod==4)&&!facing&&row==0) {
                char path[1024];snprintf(path,sizeof(path),"%s/%sshaft-cracks-fall-%d.png",folder,mod==4?"level1-":"",step);
                assert(IMG_SavePNG(offscreen_surface,path)==0);
            }
            assert(different==0);assert(memcmp(&before,&Kid,sizeof(Kid))==0&&seed==random_seed);
            SDL_FreeSurface(background);SDL_FreeSurface(expected);cases++;
        }
    }
    assert(overlaps>0);
    printf("PASS: %d falling shaft compositions; %d actor/background overlap pixels, cracks stay behind both facings\n",cases,overlaps);
}

static void check_fall_sequence(const char* folder) {
	Uint32 expected[5][2];
	for (int frame = 102; frame <= 106; ++frame) {
		capture_fall(frame, folder, 1);
		expected[frame - 102][0] = read_rgb(offscreen_surface, 236, 114);
		expected[frame - 102][1] = read_rgb(offscreen_surface, 248, 140);
	}
	for (int frame = 102; frame <= 106; ++frame) {
		capture_fall(frame, NULL, frame == 102);
		assert(read_rgb(offscreen_surface, 236, 114) == expected[frame - 102][0]);
		assert(read_rgb(offscreen_surface, 248, 140) == expected[frame - 102][1]);
	}
	puts("PASS: fall frames 102..106 occlude the overlap and preserve consecutive redraws");
}

static int same_pixels(SDL_Surface* a, SDL_Surface* b) {
	for (int y=0;y<a->h;y++) for(int x=0;x<a->w;x++)
		if(read_rgb(a,x,y)!=read_rgb(b,x,y)) return 0;
	return 1;
}

static void check_sands_dungeon_backdrop(void) {
	level_type saved_map = level;
	short saved_level = current_level, saved_room = drawn_room;
	byte saved_cutscene = is_cutscene;
	dword seed = random_seed;
	SDL_Surface* saved_target = current_target_surface;
	SDL_Surface* canvas = SDL_CreateRGBSurfaceWithFormat(0, 640, 400, 32, SDL_PIXELFORMAT_ARGB8888);
	assert(canvas);
	load_lev_spr(1); /* Earlier suites may finish with palace assets loaded. */
	current_level = 1; drawn_room = 1; is_cutscene = 0;
	level.start_room=1; /* Explicit fixture: room1 must retain its entry cage. */
	memset(level.fg, 0, sizeof(level.fg));
	memset(level.bg, 0, sizeof(level.bg));
	current_target_surface = canvas;
	/* Decorative cages are sparse/stable, entirely behind native scenery,
	 * and never write the level or gameplay RNG. Empty fixtures admit only
	 * offscreen-ceiling chains in row0; lower rows have no stone support. */
	SDL_Surface* bare_backdrop=load_image_from_pak("SANDART",2); assert(bare_backdrop);
	level_type cage_map=level;
	int cage_rooms=0;
	for(int room=1;room<=24;++room) {
		drawn_room=room;sands_begin_dungeon_pass();int pixels=0,occupied[10]={0};
		for(int y=0;y<384;++y) for(int x=0;x<640;++x) {
			Uint32 p=sands_dungeon_backdrop_pixel(x,y);
			if(p==read_rgb(bare_backdrop,x,y))continue;
			++pixels;
			occupied[x/64]=1;
			assert(y<90 && x>=64 && x<576 && x%64>=3 && x%64<61);
		}
		int cages=0;for(int col=0;col<10;++col)cages+=occupied[col];
		assert(cages<=1 && pixels<=58*90);
		cage_rooms+=pixels>0;
		SDL_SetClipRect(canvas,NULL);sands_draw_dungeon_backdrop(&rect_top);
		sands_begin_dungeon_pass();
		for(int y=0;y<384;++y) for(int x=0;x<640;++x)
			assert(read_rgb(canvas,x,y)==sands_dungeon_backdrop_pixel(x,y));
		assert(memcmp(&cage_map,&level,sizeof(level))==0 && seed==random_seed);
		if(room==1) {
			const byte spent[]={tiles_10_potion,tiles_22_sword,tiles_21_skeleton,tiles_13_mirror,tiles_11_loose,tiles_14_debris,tiles_5_stuck};
			for(unsigned state=0;state<COUNT(spent);++state) {
				memset(level.fg,spent[state],sizeof(level.fg));sands_begin_dungeon_pass();
				for(int y=0;y<384;++y) for(int x=0;x<640;++x)
					assert(read_rgb(canvas,x,y)==sands_dungeon_backdrop_pixel(x,y));
			}
			memcpy(level.fg,cage_map.fg,sizeof(level.fg));
		}
	}
	assert(cage_rooms>=6 && cage_rooms<24);
	printf("PASS: hanging cages sparse in%d/24 rooms; at most ONE per room, stable redraws, map/RNG preserved\n",cage_rooms);
	// Substituting a hazard for a supporting tile must suppress the whole
	// painting without changing any pixels outside its reserved rectangle.
	const int rooms[]={1,3,9}, centers[]={352,503,505};
	for (int i=0;i<3;i++) {
		drawn_room=rooms[i];
		int row=i!=0, pos=(drawn_room-1)*30+10*row, cx=centers[i], radius=i ? 52 : 78;
		memset(level.fg+pos,tiles_1_floor,10);
		level_type before=level;
		sands_begin_dungeon_pass();
		assert(!memcmp(&before,&level,sizeof(level)) && random_seed==seed);
		sands_draw_dungeon_backdrop(&rect_top);
		level.fg[pos+cx/64]=tiles_2_spike;
		sands_begin_dungeon_pass();
		int changed=0;
		for (int y=0;y<384;y++) for (int x=0;x<640;x++) {
			if (read_rgb(canvas,x,y)==sands_dungeon_backdrop_pixel(x,y)) continue;
			assert(abs(x-cx)<=radius && y>=row*126+5 && y<=row*126+94);
			changed++;
		}
		assert(changed>(i ? 2000 : 10000));
		level=before;
		sands_begin_dungeon_pass();
		for (int y=0;y<384;y++) for (int x=0;x<640;x++)
			assert(read_rgb(canvas,x,y)==sands_dungeon_backdrop_pixel(x,y));
		level=cage_map;
	}
	puts("PASS: barred bay, casks and pottery respect clearance, hazards and full redraws");
	SDL_FreeSurface(bare_backdrop);drawn_room=1;
	/* Room1's private placement chooses col7. These torches are equally
	 * distant on opposite sides; their wall-glow bounds stop short of the
	 * cage. Thus only its material direction can change the sampled pixels. */
	memset(level.fg,0,sizeof(level.fg));
	level.fg[3]=tiles_19_torch;sands_begin_dungeon_pass();
	sands_draw_dungeon_backdrop(&rect_top);
	SDL_Surface* lit_left=SDL_ConvertSurface(canvas,canvas->format,0);assert(lit_left);
	level.fg[3]=tiles_0_empty;level.fg[9]=tiles_19_torch;sands_begin_dungeon_pass();
	sands_draw_dungeon_backdrop(&rect_top);
	SDL_Surface* lit_right=SDL_ConvertSurface(canvas,canvas->format,0);assert(lit_right);
	int left_sheen=0,right_sheen=0;
	for(int y=24;y<90;++y)for(int x=451;x<509;++x) {
		int l=read_rgb(lit_left,x,y)>>16,r=read_rgb(lit_right,x,y)>>16;
		if(x<478)left_sheen+=l-r;
		if(x>482)right_sheen+=r-l;
	}
	assert(left_sheen>500 && right_sheen>500);
	const char* cage_output=getenv("SDLPOP_CLIMB_TEST_OUTPUT");
	if(cage_output) {
		char path[1024];snprintf(path,sizeof(path),"%s/cage-light-from-left.png",cage_output);
		assert(IMG_SavePNG(lit_left,path)==0);
		snprintf(path,sizeof(path),"%s/cage-light-from-right.png",cage_output);
		assert(IMG_SavePNG(lit_right,path)==0);
	}
	/* x671 is closer than x287 to the cage centre x480. With both lit,
	 * the nearest torch must win; adding a farther torch cannot flip it. */
	level.fg[3]=tiles_19_torch;sands_begin_dungeon_pass();
	for(int y=0;y<90;++y)for(int x=451;x<509;++x)
		assert(sands_dungeon_backdrop_pixel(x,y)==read_rgb(lit_right,x,y));
	/* Moving the right torch down a row makes the left torch nearer. */
	level.fg[9]=tiles_0_empty;level.fg[19]=tiles_19_torch;sands_begin_dungeon_pass();
	for(int y=0;y<90;++y)for(int x=451;x<509;++x)
		assert(sands_dungeon_backdrop_pixel(x,y)==read_rgb(lit_left,x,y));
	SDL_FreeSurface(lit_left);SDL_FreeSurface(lit_right);
	memcpy(level.fg,cage_map.fg,sizeof(level.fg));
	printf("PASS: cage sheen follows nearest torch left/right and across rows (red-edge gains%d/%d); map/RNG preserved\n",left_sheen,right_sheen);
	SDL_FillRect(canvas, NULL, SDL_MapRGB(canvas->format, 170, 17, 204));
	sands_begin_dungeon_pass(); assert(sands_dungeon_backdrop_ready());
	Uint32 unlit = sands_dungeon_backdrop_pixel(288, 160);
	/* The actual flame151 is31x36, origin(0,34). For map(row1,col4),
	 * its NEXT-cell anchor gives physical bounds(336,130)..(367,166). */
	Uint32 unlit_center = sands_dungeon_backdrop_pixel(351, 148);
	Uint32 unlit_left = sands_dungeon_backdrop_pixel(311, 148);
	Uint32 unlit_right = sands_dungeon_backdrop_pixel(391, 148);
	Uint32 unlit_wide = sands_dungeon_backdrop_pixel(471, 148);
	Uint32 unlit_tall = sands_dungeon_backdrop_pixel(351, 258);
	Uint32 unlit_linked = sands_dungeon_backdrop_pixel(31, 148);
	Uint32 far = sands_dungeon_backdrop_pixel(0, 0);
	SDL_Rect clip = {60, 70, 80, 90}, after;
	SDL_SetClipRect(canvas, &clip);
	assert(sands_draw_dungeon_backdrop(&rect_top));
	SDL_GetClipRect(canvas, &after);
	assert(memcmp(&clip, &after, sizeof(clip)) == 0);
	assert(read_rgb(canvas, 65, 75) == sands_dungeon_backdrop_pixel(65, 75));
	assert(read_rgb(canvas, 59, 75) == 0xAA11CC);
	assert(read_rgb(canvas, 65, 390) == 0xAA11CC);
	assert(sands_dungeon_backdrop_pixel(-1, 20) == 0);
	SDL_SetClipRect(canvas, NULL);
	SDL_Surface* mask = SDL_CreateRGBSurfaceWithFormat(0, 4, 4, 32, SDL_PIXELFORMAT_ARGB8888);
	assert(mask); SDL_FillRect(mask, NULL, 0);
	*(Uint32*)mask->pixels = 0xFFFFFFFF;
	mark_native_resolution_image(mask);
	draw_native_image_physical_blit(mask, 30, 30, blitters_9_black);
	assert(read_rgb(canvas, 30, 30) == sands_dungeon_backdrop_pixel(30, 30));
	assert(read_rgb(canvas, 31, 30) == 0xAA11CC);
	SDL_FillRect(mask, NULL, 0xFF000000);
	*(Uint32*)mask->pixels = 0xFFFFAA22;
	assert(sands_draw_dungeon_flame(mask, 0, 40, 40));
	assert(read_rgb(canvas, 40, 40) == 0xFFAA22);
	assert(read_rgb(canvas, 41, 40) == sands_dungeon_backdrop_pixel(41, 40));
	SDL_FreeSurface(mask);
	/* Independent physical-pixel oracle for every authored flame opacity.
	 * Refill the native matte even when a tip shrinks between two poses. */
	int flame_alpha_size=0;
	byte* flame_alpha=load_data_from_pak("PRINCE",151,"fal",&flame_alpha_size);
	assert(flame_alpha && flame_alpha_size==31*36*9);
	int flame_pixels=0;
	for(int frame=0;frame<9;++frame) {
		SDL_Surface* fire=get_image(id_chtab_1_flameswordpotion,frame);assert(fire);
		SDL_Surface* rgba=SDL_ConvertSurfaceFormat(fire,SDL_PIXELFORMAT_ARGB8888,0);assert(rgba);
		SDL_FillRect(canvas,NULL,SDL_MapRGB(canvas->format,170,17,204));
		assert(sands_draw_dungeon_flame(fire,151+frame,336,130));
		for(int y=0;y<36;++y)for(int x=0;x<31;++x) {
			Uint32 p=*(Uint32*)((byte*)rgba->pixels+y*rgba->pitch+x*4);
			if(!(p>>24)) continue;
			int a=flame_alpha[frame*1116+y*31+x];
			Uint32 back=sands_dungeon_backdrop_pixel(336+x,130+y),expect=0;
			for(int shift=0;shift<=16;shift+=8)expect|=MIN(255,((p>>shift)&255)+((back>>shift)&255)*(255-a)/255)<<shift;
			assert(read_rgb(canvas,336+x,130+y)==expect);++flame_pixels;
		}
		SDL_FreeSurface(rgba);
	}
	free(flame_alpha);
	printf("PASS: Soft Amber translucent edges and clearing matte match%d independent physical-pixel blends\n",flame_pixels);
	sands_end_dungeon_pass(); assert(!sands_dungeon_backdrop_ready());
	level.fg[14] = tiles_19_torch;
	sands_begin_dungeon_pass();
	Uint32 lit = sands_dungeon_backdrop_pixel(288, 160);
	assert((lit >> 16) > (unlit >> 16));
	assert(((lit >> 8) & 255) > ((unlit >> 8) & 255));
	Uint32 center = sands_dungeon_backdrop_pixel(351, 148);
	assert((center >> 16) - (unlit_center >> 16) == 72);
	assert(((center >> 8) & 255) - ((unlit_center >> 8) & 255) == 43);
	int left_gain = (sands_dungeon_backdrop_pixel(311, 148) >> 16) - (unlit_left >> 16);
	int right_gain = (sands_dungeon_backdrop_pixel(391, 148) >> 16) - (unlit_right >> 16);
	assert(left_gain == right_gain && left_gain < 72);
	assert((sands_dungeon_backdrop_pixel(471,148) >> 16) > (unlit_wide >> 16));
	assert((sands_dungeon_backdrop_pixel(351,258) >> 16) > (unlit_tall >> 16));
	assert(sands_dungeon_backdrop_pixel(0, 0) == far);
	/* Reflections belong only to registered horizontal floor pixels, at the
	 * actual torch X and native surface Y. Transparent and upright pixels
	 * must remain exact; this same helper is used by BACK, MID and climb edges. */
	SDL_Surface* floor = get_image(id_chtab_6_environment, 40);
	SDL_FillRect(canvas, NULL, SDL_MapRGB(canvas->format, 170, 17, 204));
	draw_native_image_physical(floor, 320, 220);
	SDL_Surface* plain = SDL_ConvertSurface(canvas, canvas->format, 0); assert(plain);
	assert(sands_draw_dungeon_floor(floor, 241, 320, 220, blitters_10h_transp));
	int mask_size = 0, reflected = 0;
	byte* light_mask = load_data_from_pak("VDUNGEON", 241, "shn", &mask_size);
	assert(light_mask && mask_size == floor->w * floor->h);
	for (int y = 0; y < floor->h; ++y) for (int x = 0; x < floor->w; ++x) {
		Uint32 before = read_rgb(plain, 320+x, 220+y), after = read_rgb(canvas, 320+x, 220+y);
		if (!light_mask[y*floor->w+x]) assert(before == after);
		if (before == after) continue;
		++reflected;
		int red = (after >> 16) - (before >> 16);
		int green = ((after >> 8) & 255) - ((before >> 8) & 255);
		int blue = (after & 255) - (before & 255);
		assert(red >= 0 && green >= 0 && blue >= 0);
		assert(red >= green || (after >> 16) == 255);
		assert(green >= blue || ((after >> 8) & 255) == 255);
		assert(red > 0 || (before >> 16) == 255);
	}
	assert(reflected > 500);
	Uint32 outside_floor_clip = read_rgb(canvas, 339, 230);
	SDL_Rect floor_clip = {340, 230, 10, 8}; SDL_SetClipRect(canvas, &floor_clip);
	SDL_FillRect(canvas, NULL, 0);
	assert(sands_draw_dungeon_floor(floor, 241, 320, 220, blitters_10h_transp));
	SDL_GetClipRect(canvas, &after); assert(memcmp(&floor_clip, &after, sizeof(after)) == 0);
	assert(read_rgb(canvas, 339, 230) == outside_floor_clip);
	SDL_SetClipRect(canvas, NULL);
	assert(!sands_draw_dungeon_floor(floor, 241, 320, 220, blitters_9_black));
	assert(!sands_draw_dungeon_floor(floor, 241, 320, 220, blitters_3_xor));
	free(light_mask); SDL_FreeSurface(plain);
	/* All native climb cutouts must sample the same lit pixels as the full
	 * floor at their SHPD origins, including thin silhouettes near the bevel. */
	SDL_FillRect(canvas, NULL, SDL_MapRGB(canvas->format, 170, 17, 204));
	assert(sands_draw_dungeon_floor(floor, 241, 320, 220, blitters_10h_transp));
	SDL_Surface* lit_floor = SDL_ConvertSurface(canvas, canvas->format, 0); assert(lit_floor);
	short bx, by; assert(get_native_image_origin(floor, &bx, &by));
	for (int rid = 220; rid <= 227; ++rid) {
		SDL_Surface* cutout = get_image(id_chtab_6_environment, rid - 201);
		short mx, my; assert(get_native_image_origin(cutout, &mx, &my));
		SDL_FillRect(canvas, NULL, SDL_MapRGB(canvas->format, 170, 17, 204));
		assert(sands_draw_dungeon_floor(cutout, rid, 320+bx-mx, 220+by-my, blitters_10h_transp));
		for (int y=196; y<248; ++y) for (int x=320; x<384; ++x)
			if (read_rgb(canvas,x,y) != 0xAA11CC) assert(read_rgb(canvas,x,y) == read_rgb(lit_floor,x,y));
	}
	SDL_FreeSurface(lit_floor);
	level.roomlinks[0].left = 2;
	level.fg[30 + 19] = tiles_30_torch_with_debris;
	sands_begin_dungeon_pass();
	assert((sands_dungeon_backdrop_pixel(31, 148) >> 16) - (unlit_linked >> 16) == 72);
	/* A side frieze rises one row for every two columns of depth. Its upper
	 * portion belongs to corner362; neither piece may paint outside its mask. */
	SDL_FillRect(canvas, NULL, SDL_MapRGB(canvas->format, 170, 17, 204));
	SDL_Surface* side = get_image(id_chtab_7_environmentwall, 0);
	SDL_Surface* corner = get_image(id_chtab_7_environmentwall, 1);
	assert(side && corner);
	sands_draw_dungeon_side_frieze(side, 64, 126, 0);
	assert(read_rgb(canvas, 64, 126) != 0xAA11CC);
	assert(read_rgb(canvas, 84, 126) != 0xAA11CC);
	assert(read_rgb(canvas, 104, 126) == 0xAA11CC);
	sands_draw_dungeon_side_frieze(corner, 64, 102, 1);
	assert(read_rgb(canvas, 104, 108) != 0xAA11CC);
	assert(read_rgb(canvas, 104, 103) == 0xAA11CC);
	SDL_FillRect(canvas, NULL, SDL_MapRGB(canvas->format, 170, 17, 204));
	level.fg[0] = tiles_20_wall; level.bg[0] = 0;
	sands_draw_dungeon_side_frieze(side, 64, 126, 0);
	assert(read_rgb(canvas, 64, 126) == 0xAA11CC);
	level.fg[0] = tiles_0_empty;
	SDL_Rect side_clip = {80, 100, 20, 50};
	SDL_SetClipRect(canvas, &side_clip);
	sands_draw_dungeon_side_frieze(corner, 64, 102, 1);
	SDL_GetClipRect(canvas, &after);
	assert(memcmp(&side_clip, &after, sizeof(side_clip)) == 0);
	assert(read_rgb(canvas, 104, 108) == 0xAA11CC);
	SDL_SetClipRect(canvas, NULL);
	/* The screenshot's L1/R20 arrangement: wall / narrow capped recess /
	 * wall. Close only the14px behind the50px native side; real uncapped
	 * passages and wider openings retain the distant wall. */
	memset(level.fg, 0, sizeof(level.fg)); memset(level.bg, 0, sizeof(level.bg));
	level.fg[23] = level.fg[25] = tiles_20_wall;
	sands_begin_dungeon_pass(); Uint32 open_recess = sands_dungeon_backdrop_pixel(310, 300);
	level.fg[14] = tiles_1_floor;
	sands_begin_dungeon_pass();
	SDL_Surface* backing = load_image_from_pak("SANDART", 4); assert(backing);
	for (int y = 0; y < 126; ++y) for (int x = 0; x < 14; ++x)
		assert(sands_dungeon_backdrop_pixel(306+x, 252+y) == read_rgb(backing, x, y));
	assert(sands_dungeon_backdrop_pixel(310, 300) != open_recess);
	level.fg[25] = tiles_0_empty; sands_begin_dungeon_pass();
	assert(sands_dungeon_backdrop_pixel(310, 300) == open_recess);
	assert(!sands_draw_dungeon_floor(floor, 241, 320, 220, blitters_10h_transp)); /* no torches */
	level.fg[25] = tiles_20_wall; level.fg[14] = tiles_11_loose; sands_begin_dungeon_pass();
	assert(sands_dungeon_backdrop_pixel(310, 300) == read_rgb(backing, 4, 48));
	short saved_redraw = need_full_redraw; need_full_redraw = 0;
	get_room_address(1); remove_loose(1, 14); assert(need_full_redraw);
	need_full_redraw = saved_redraw; sands_begin_dungeon_pass();
	assert(sands_dungeon_backdrop_pixel(310, 300) == open_recess);
	SDL_FreeSurface(backing);
	/* Darker intact stones vary by room, but a private coordinate hash
	 * keeps BACK/MID/FORE refreshes and revisit positions identical. */
	SDL_Surface* wall = get_image(id_chtab_7_environmentwall, 3); assert(wall);
	SDL_FillRect(canvas, NULL, SDL_MapRGB(canvas->format,170,17,204));
	for(int col=0;col<10;++col) draw_native_image_physical(wall,col*64,252);
	SDL_Surface* intact = SDL_ConvertSurface(canvas,canvas->format,0); assert(intact);
	for(int col=0;col<10;++col) assert(sands_draw_dungeon_wall(wall,col*64,252,blitters_10h_transp));
	SDL_Surface* broken = SDL_ConvertSurface(canvas,canvas->format,0); assert(broken);
	int stone_mask_size=0;
	byte* stone_mask=load_data_from_pak("SANDART",6,"msk",&stone_mask_size);
	assert(stone_mask && stone_mask_size==64*126);
	int whole_stones[10][2]; memset(whole_stones,-1,sizeof(whole_stones));
	int damage_pixels=0;
	for(int y=252;y<372;++y) for(int x=0;x<640;++x)
	{
		Uint32 before=read_rgb(intact,x,y), after=read_rgb(canvas,x,y);
		damage_pixels += before != after;
		int br=before>>16,bg=(before>>8)&255,bb=before&255;
		int ar=after>>16,ag=(after>>8)&255,ab=after&255;
		int v=(y+2)%126,masked=stone_mask[v*64+x%64];
		if(!masked) assert(before==after); /* joints and continuous course */
		else if(br+bg+bb>20) {
			int* whole=&whole_stones[x/64][v<63 ? 0 : 1];
			if(*whole<0) *whole=before!=after;
			assert(*whole==(before!=after)); /* entire stone gets one decision */
		}
		assert(ar<=br && ag<=bg && ab<=bb);
		assert(ar*255>=br*165-255 && ag*255>=bg*165-255 && ab*255>=bb*165-255);
		assert(abs(ar*bg-ag*br)<=MAX(br,bg));
		assert(abs(ab*bg-ag*bb)<=MAX(bb,bg)); /* same hue/grain, no pasted art */
	}
	assert(damage_pixels>200);
	assert(damage_pixels<640*120/3); /* a few darker stones, not a wall-wide tint */
	printf("WALL BLOCK audit: %d pixels darkened; original hue, grain and joints preserved\n",damage_pixels);
	free(stone_mask);
	sands_begin_dungeon_pass(); SDL_FillRect(canvas,NULL,SDL_MapRGB(canvas->format,170,17,204));
	for(int col=9;col>=0;--col) assert(sands_draw_dungeon_wall(wall,col*64,252,blitters_10h_transp));
	for(int y=252;y<372;++y) for(int x=0;x<640;++x) assert(read_rgb(canvas,x,y)==read_rgb(broken,x,y));
	SDL_Rect damage_clip = {130,280,12,20}; SDL_SetClipRect(canvas,&damage_clip);
	Uint32 untouched = read_rgb(canvas,129,280);
	assert(sands_draw_dungeon_wall(wall,128,252,blitters_10h_transp));
	SDL_GetClipRect(canvas,&after); assert(memcmp(&damage_clip,&after,sizeof(after))==0);
	assert(read_rgb(canvas,129,280)==untouched); SDL_SetClipRect(canvas,NULL);
	drawn_room=2; sands_begin_dungeon_pass();
	for(int col=0;col<10;++col) assert(sands_draw_dungeon_wall(wall,col*64,252,blitters_10h_transp));
	int varied=0;
	for(int y=252;y<372;++y) for(int x=0;x<640;++x) varied += read_rgb(canvas,x,y)!=read_rgb(broken,x,y);
	assert(varied>200); drawn_room=1;
	assert(!sands_draw_dungeon_wall(wall,0,252,blitters_9_black));
	assert(!sands_draw_dungeon_wall(wall,0,252,blitters_3_xor));
	SDL_FreeSurface(intact); SDL_FreeSurface(broken);
	memset(level.fg,0,sizeof(level.fg)); memset(level.bg,0,sizeof(level.bg));
	/* L1/R12 raised opener: keep the original wedge at physical y92, but
	 * cover only the two pixels beneath each native sloping edge column. */
	SDL_Surface* plate_side=get_image(id_chtab_6_environment,41); assert(plate_side);
	level.fg[3]=tiles_15_opener; sands_begin_dungeon_pass();
	SDL_FillRect(canvas,NULL,SDL_MapRGB(canvas->format,170,17,204));
	draw_native_image_physical(plate_side,256,92);
	SDL_Surface* bare_plate=SDL_ConvertSurface(canvas,canvas->format,0); assert(bare_plate);
	assert(sands_draw_dungeon_floor(plate_side,242,256,92,blitters_10h_transp));
	for(int x=0;x<50;++x) {
		int last=-1;
		for(int y=0;y<plate_side->h;++y) if(read_rgb(bare_plate,256+x,92+y)!=0xAA11CC) {
			last=y; assert(read_rgb(canvas,256+x,92+y)==read_rgb(bare_plate,256+x,92+y));
		}
		assert(last>=0);
		assert(read_rgb(canvas,256+x,92+last+1)!=0xAA11CC);
		assert(read_rgb(canvas,256+x,92+last+2)!=0xAA11CC);
		assert(read_rgb(canvas,256+x,92+last+3)==0xAA11CC);
	}
	assert(!sands_draw_dungeon_floor(plate_side,242,256,94,blitters_10h_transp));
	SDL_FreeSurface(bare_plate);
	sands_end_dungeon_pass();
	current_level = 4; sands_begin_dungeon_pass(); assert(!sands_dungeon_backdrop_ready());
	current_level = 1; is_cutscene = 1; sands_begin_dungeon_pass(); assert(!sands_dungeon_backdrop_ready());
	sands_end_dungeon_pass();
	assert(seed == random_seed);
	load_lev_spr(saved_level);
	level = saved_map; current_level = saved_level; drawn_room = saved_room; is_cutscene = saved_cutscene;
	load_room_links(); current_target_surface = saved_target;
	SDL_FreeSurface(canvas);
	puts("PASS: dungeon backdrop clip/HUD bounds, mask/flame mattes, enlarged centered torch pools, masked warm floor reflections, intact darker stone variation, capped14px wall recess, projected side-frieze/corner masks, opener support, scene scope and RNG preservation");
}

static SDL_Surface* sheath_body(int frame, int facing, int owned, int drawn, int peel) {
	free_peels(); memset(table_counts,0,sizeof(table_counts)); reset_obj_clip();
	current_target_surface=offscreen_surface; set_clip_rect(&rect_top);
	SDL_FillRect(offscreen_surface,NULL,SDL_MapRGB(offscreen_surface->format,32,48,64));
	Kid=(char_type){0}; Kid.charid=charid_0_kid; Kid.room=1; Kid.x=140; Kid.y=160;
	Kid.frame=frame; Kid.direction=facing?dir_FF_left:dir_0_right; Kid.alive=-1;
	Kid.sword=drawn?sword_2_drawn:sword_0_sheathed; have_sword=owned;
	loadkid(); load_frame_to_obj();
	if (!get_image(id_chtab_2_kid,obj_id)) return NULL;
	sbyte xh,xl; x_to_xh_and_xl(obj_x,&xh,&xl);
	assert(add_midtable(id_chtab_2_kid,obj_id+1,xh,xl,obj_y,blitters_10h_transp,peel));
	char_type before=Kid; dword seed=random_seed;
	draw_mid(0);
	assert(memcmp(&before,&Kid,sizeof(Kid))==0 && seed==random_seed);
	return SDL_ConvertSurface(offscreen_surface,offscreen_surface->format,0);
}

static void check_sands_sheath(const char* output) {
	assert(uses_sands_time()); int cases=0;
	for(int facing=0;facing<2;facing++) for(int frame=1;frame<=240;frame++) {
		SDL_Surface* bare=sheath_body(frame,facing,0,0,0);
		if(!bare) continue; /* Unused frame-table holes have no body sprite. */
		SDL_Surface* owned=sheath_body(frame,facing,-1,0,0);
		/* Every starting/running pose must carry the hip sword, never blink. */
		if(frame<=15) assert(!same_pixels(bare,owned));
		SDL_Surface* drawn=sheath_body(frame,facing,-1,1,0);
		assert(same_pixels(bare,drawn));
		SDL_FreeSurface(drawn);
		drawn=sheath_body(frame,facing,-1,0,1);
		assert(same_pixels(drawn,owned)); SDL_FreeSurface(drawn);
		restore_peels();
		for(int y=0;y<384;y++) for(int x=0;x<640;x++)
			assert(read_rgb(offscreen_surface,x,y)==0x203040);
		if(output && !facing && (frame<=15 || frame==109 || frame==141)) {
			char path[1024]; snprintf(path,sizeof(path),"%s/waist-sword-frame-%03d.png",output,frame);
			assert(IMG_SavePNG(owned,path)==0);
		}
		SDL_FreeSurface(bare); SDL_FreeSurface(owned); cases++;
	}
	Kid.frame=15; have_sword=0; Kid.sword=sword_0_sheathed;
	assert(!sands_time_show_sheathed_sword()); /* actual L1 ownership state */
	have_sword=-1; assert(sands_time_show_sheathed_sword());
	is_cutscene=1; assert(!sands_time_show_sheathed_sword()); is_cutscene=0;
	for(int frame=229;frame<238;frame++) { Kid.frame=frame; assert(!sands_time_show_sheathed_sword()); }
	printf("SHEATH AUDIT: ownership/pickup/drawn/cutscene gating, all 30 run/stand poses visible, %d valid poses/both facings, exact peel restoration; gameplay actor/RNG unchanged\n",cases);
	assert(cases>=440);
	if(output) {
		current_target_surface=onscreen_surface_; set_clip_rect(&screen_rect);
		load_title_images(1); draw_full_image(TITLE_MAIN); draw_full_image(TITLE_POP); draw_full_image(TITLE_MECHNER);
		char path[1024]; snprintf(path,sizeof(path),"%s/sands-title-runtime.png",output);
		assert(IMG_SavePNG(onscreen_surface_,path)==0);
		draw_full_image(STORY_FRAME); draw_full_image(STORY_ABSENCE);
		snprintf(path,sizeof(path),"%s/sands-story-runtime.png",output);
		assert(IMG_SavePNG(onscreen_surface_,path)==0); release_title_images();
	}
}

static void check_palace_flame_blends(void) {
	assert(uses_sands_time());
	load_lev_spr(4);
	level_type map=level; dword seed=random_seed;
	SDL_Surface* saved=current_target_surface;
	SDL_Surface* canvas=SDL_CreateRGBSurfaceWithFormat(0,640,384,32,SDL_PIXELFORMAT_ARGB8888);
	assert(canvas); current_target_surface=canvas;
	sands_begin_palace_pass();
	assert(sands_draw_palace_backdrop(&rect_top));
	SDL_Surface* back=SDL_ConvertSurfaceFormat(canvas,SDL_PIXELFORMAT_ARGB8888,0); assert(back);
	int size=0;byte* mask=load_data_from_pak("PALFLAME",151,"fal",&size);
	assert(mask && size==31*36*9);
	/* A single isolated torch must light the actual flame centre and reach
	 * beyond the previous136px pool, without changing map/RNG state. */
	short saved_room=drawn_room;
	drawn_room=1;memset(level.fg,tiles_20_wall,sizeof(level.fg));
	memset(level.bg,0,sizeof(level.bg));
	level.roomlinks[0].left=0;level.fg[14]=tiles_1_floor;
	sands_begin_palace_pass();assert(sands_draw_palace_backdrop(&rect_top));
	SDL_Surface* unlit=SDL_ConvertSurfaceFormat(canvas,SDL_PIXELFORMAT_ARGB8888,0);assert(unlit);
	level.fg[14]=tiles_19_torch;
	sands_begin_palace_pass();assert(sands_draw_palace_backdrop(&rect_top));
	short ox,oy;assert(get_native_image_origin(get_image(id_chtab_1_flameswordpotion,0),&ox,&oy));
	int left=31,right=0,top=36,bottom=0;
	for(int y=0;y<36;++y)for(int x=0;x<31;++x)if(mask[y*31+x]>=32) {
		left=MIN(left,x);right=MAX(right,x);top=MIN(top,y);bottom=MAX(bottom,y);
	}
	int cx=4*64+2*(32+9)-ox+(left+right)/2;
	int cy=126+2*(63-4-42)-oy+(top+bottom)/2;
	assert((read_rgb(canvas,cx,cy)>>16)-(read_rgb(unlit,cx,cy)>>16)>=65);
	assert((read_rgb(canvas,cx+140,cy)>>16)-(read_rgb(unlit,cx+140,cy)>>16)>=3);
	assert(read_rgb(canvas,cx+174,cy)==read_rgb(unlit,cx+174,cy));
	SDL_FreeSurface(unlit);level=map;drawn_room=saved_room;
	sands_begin_palace_pass();assert(sands_draw_palace_backdrop(&rect_top));
	SDL_FreeSurface(back);back=SDL_ConvertSurfaceFormat(canvas,SDL_PIXELFORMAT_ARGB8888,0);assert(back);
	puts("PASS: palace glow centred on private flame, strong core, enlarged168px pool, untouched pixels outside pool");
	int checked=0;
	for(int frame=0;frame<9;++frame) {
		SDL_Surface* private=load_image_from_pak("PALFLAME",151+frame);assert(private);
		SDL_Surface* rgba=SDL_ConvertSurfaceFormat(private,SDL_PIXELFORMAT_ARGB8888,0);assert(rgba);
		SDL_FreeSurface(private);
		SDL_FillRect(canvas,NULL,SDL_MapRGB(canvas->format,170,17,204));
		/* The production caller still supplies the shared native frame. Only
		 * palace composition must substitute private colours AND opacity. */
		assert(sands_draw_palace_flame(get_image(id_chtab_1_flameswordpotion,frame),151+frame,336,130));
		for(int y=0;y<36;++y)for(int x=0;x<31;++x) {
			Uint32 p=*(Uint32*)((byte*)rgba->pixels+y*rgba->pitch+x*4);
			if(!(p>>24)) continue;
			int a=mask[frame*1116+y*31+x];
			Uint32 bg=read_rgb(back,336+x,130+y),expect=0;
			for(int shift=0;shift<=16;shift+=8)
				expect|=MIN(255,((p>>shift)&255)+((bg>>shift)&255)*(255-a)/255)<<shift;
			assert(read_rgb(canvas,336+x,130+y)==expect);++checked;
		}
		SDL_FreeSurface(rgba);
	}
	free(mask);SDL_FreeSurface(back);sands_end_palace_pass();
	current_target_surface=saved;SDL_FreeSurface(canvas);
	assert(seed==random_seed && memcmp(&map,&level,sizeof(map))==0);
	printf("PASS: private palace flame colours/opacity match%d independent physical-pixel blends; map/RNG preserved\n",checked);
}

void __wrap_draw_tables(void) {
	if (!tested && current_level == 1 && chtab_addrs[id_chtab_6_environment] &&
	    chtab_addrs[id_chtab_2_kid]) {
		tested = 1;
		/* These reference composites contain unlit sprite layers. Test both
		 * shadow settings separately in test_character_shadows. */
		dynamic_character_shadows = 0;
		if (getenv("SDLPOP_HANG_TORCH_ONLY_AUDIT")) {
			check_sands_hanging_torches(getenv("SDLPOP_CLIMB_TEST_OUTPUT"));
			exit(0);
		}
		if (getenv("SDLPOP_TORCH_ONLY_AUDIT")) {
			check_sands_torches(getenv("SDLPOP_CLIMB_TEST_OUTPUT"));
			exit(0);
		}
		if (getenv("SDLPOP_FLAME_LIFECYCLE_AUDIT")) {
			assert(uses_sands_time());
			SDL_Rect before,after;current_target_surface=offscreen_surface;
			SDL_GetClipRect(current_target_surface,&before);
			for(int palace=0;palace<2;++palace) {
				load_lev_spr(palace?4:1);
				dword seed=random_seed;level_type map=level;
				for(int pass=0;pass<20;++pass) {
					sands_begin_dungeon_pass();
					assert(palace ? sands_is_palace_scene() : sands_dungeon_backdrop_ready());
					for(int frame=0;frame<9;++frame) {
						SDL_Surface* image=get_image(id_chtab_1_flameswordpotion,frame);
						assert(sands_draw_dungeon_flame(image,151+frame,336,130));
						assert(sands_draw_dungeon_flame(image,151+frame,-12,360));
					}
					const int surfaces[]={241,247,293,346};
					for(int i=0;i<COUNT(surfaces);++i) {
						SDL_Surface* image=get_image(id_chtab_6_environment,surfaces[i]-201);
						sands_draw_dungeon_floor(image,surfaces[i],336,130,blitters_10h_transp);
						sands_draw_dungeon_floor(image,surfaces[i],-12,360,blitters_10h_transp);
					}
					sands_end_dungeon_pass();assert(!sands_dungeon_backdrop_ready());
				}
				assert(seed==random_seed && memcmp(&map,&level,sizeof(map))==0);
				if(palace) {
					short saved_room=drawn_room;
					/* Exercise selected/unselected arch allocation, full draws,
					 * clipped fragments and offscreen requests in a short leak run. */
					memset(level.fg,tiles_20_wall,sizeof(level.fg));
					for(int room=1;room<=24;++room) {
						drawn_room=room; sands_begin_palace_pass();
						sands_draw_palace_wall_accent(0,0,640,384);
						sands_draw_palace_wall_accent(64,140,21,17);
						sands_draw_palace_wall_accent(-100,-100,10,10);
						sands_end_palace_pass();
					}
					level=map; drawn_room=saved_room;
					assert(seed==random_seed);
				}
			}
			SDL_GetClipRect(current_target_surface,&after);
			assert(memcmp(&before,&after,sizeof(before))==0);
			/* This early test exit bypasses normal audio shutdown. Match
			 * the established lifecycle harness before leak accounting. */
			stop_sounds();free_all_sounds();
			puts("FLAME LIFECYCLE AUDIT:40 dungeon/palace pass allocations/releases,720 full/clipped flames,320 floor/matte calls; map/RNG/clip preserved");
			puts("ARCH LIFECYCLE AUDIT:24 additional palace passes;72 full/partial/offscreen requests; map/RNG/clip preserved");
			exit(0);
		}
		if (getenv("SDLPOP_LIFECYCLE_AUDIT")) {
			check_native_lifecycle();
			exit(0);
		}
		check_climb_masks();
		check_actor_placement();
		check_sequence(getenv("SDLPOP_CLIMB_TEST_OUTPUT"));
		check_special_ledges();
		check_airborne_overlay();
		check_fall_sequence(getenv("SDLPOP_CLIMB_TEST_OUTPUT"));
		check_background_cracks(getenv("SDLPOP_CLIMB_TEST_OUTPUT"));
		if (getenv("SDLPOP_FLOOR_AUDIT")) check_interactive_floors(getenv("SDLPOP_CLIMB_TEST_OUTPUT"));
		if (getenv("SDLPOP_ARCHITECTURE_AUDIT")) check_animated_architecture(getenv("SDLPOP_CLIMB_TEST_OUTPUT"));
		if (getenv("SDLPOP_PALACE_AUDIT")) check_palace_walls(getenv("SDLPOP_CLIMB_TEST_OUTPUT"));
		if (getenv("SDLPOP_PROPS_AUDIT")) check_native_props(getenv("SDLPOP_CLIMB_TEST_OUTPUT"));
		if (getenv("SDLPOP_TORCH_AUDIT")) {
			check_sands_torches(getenv("SDLPOP_CLIMB_TEST_OUTPUT"));
			check_palace_flame_blends();
			check_sands_hanging_torches(getenv("SDLPOP_CLIMB_TEST_OUTPUT"));
		}
		if (getenv("SDLPOP_COMBAT_AUDIT")) check_native_combat(getenv("SDLPOP_CLIMB_TEST_OUTPUT"));
		if (getenv("SDLPOP_WORLD_AUDIT")) check_native_world(getenv("SDLPOP_CLIMB_TEST_OUTPUT"));
		if (getenv("SDLPOP_UI_AUDIT")) check_native_ui(getenv("SDLPOP_CLIMB_TEST_OUTPUT"));
		if (uses_sands_time()) check_sands_dungeon_backdrop();
		if (getenv("SDLPOP_SHEATH_AUDIT")) {
			check_sands_sheath(getenv("SDLPOP_CLIMB_TEST_OUTPUT"));
			check_sands_combat(getenv("SDLPOP_CLIMB_TEST_OUTPUT"));
		}
		if (getenv("SDLPOP_CUTSCENE_AUDIT")) {
			if (uses_sands_time()) check_sands_cutscenes(getenv("SDLPOP_CLIMB_TEST_OUTPUT"));
			else check_native_cutscenes(getenv("SDLPOP_CLIMB_TEST_OUTPUT"));
		}
		/* This wrapper exits before normal shutdown. Release converted
		 * samples as in the short flame lifecycle test above. */
		stop_sounds();
		free_all_sounds();
		exit(0);
	}
	__real_draw_tables();
}
