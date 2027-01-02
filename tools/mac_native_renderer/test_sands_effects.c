// SPDX-License-Identifier: GPL-3.0-or-later
#include "common.h"
#include "pak.h"
#include <assert.h>

static byte first[640*384*3], second[sizeof(first)];
static int face;
static bool baseline;

static void scene(int level_id) {
	free_peels();
	if (current_level != level_id) load_lev_spr(level_id);
	sands_fx_reset();
	memset(level.fg,0,sizeof(level.fg));
	memset(level.bg,0,sizeof(level.bg));
	memset(level.roomlinks,0,sizeof(level.roomlinks));
	memset(level.fg + 10,tiles_1_floor,10);
	memset(level.fg + 20,tiles_20_wall,10);
	level.fg[12] = level.fg[16] = tiles_19_torch;
	drawn_room = 1;
	load_room_links();
	get_room_address(1);
	is_blind_mode = mobs_count = trobs_count = hitp_delta = guardhp_delta = 0;
	hitp_max = guardhp_max = hitp_curr = guardhp_curr = 3;
	have_sword = -1;
	Kid = (char_type){.room=1, .x=face?136:123, .y=y_land[2], .curr_row=1, .curr_col=4,
	                  .frame=154, .direction=face?dir_FF_left:dir_0_right, .alive=-1, .sword=sword_2_drawn};
	Guard = (char_type){.room=1, .x=face?123:136, .y=y_land[2], .curr_row=1, .curr_col=5,
	                    .frame=158, .direction=face?dir_0_right:dir_FF_left, .alive=-1,
	                    .charid=charid_2_guard, .sword=sword_2_drawn};
	need_full_redraw = different_room = 0;
}

static void render(byte *dest, const char *name, int tick, bool incremental) {
	SDL_Surface *s = offscreen_surface;
	assert(s->pitch*s->h == sizeof(first));
	char_type kid = Kid, guard = Guard;
	dword seed = random_seed;
	level_type map = level;
	if (incremental) {
		memset(table_counts,0,sizeof(table_counts));
		draw_moving();
		draw_tables();
	} else redraw_screen(0);
	assert(!memcmp(&kid,&Kid,sizeof(Kid)) && !memcmp(&guard,&Guard,sizeof(Guard)));
	assert(!memcmp(&map,&level,sizeof(map)) && seed == random_seed);
	memcpy(dest,s->pixels,sizeof(first));
	if (name && uses_sands_time()) {
		char path[1024];
		snprintf(path,sizeof(path),"%s/%s%s-%d-%d-%d.png",getenv("FX_OUTPUT"),baseline?"before-":"",name,current_level,face,tick);
		copy_screen_rect(&rect_top);
		assert(!IMG_SavePNG(onscreen_surface_,path));
	}
}

static int differences(void) {
	int count = 0;
	for (size_t i=0; i<sizeof(first); i+=3)
		if (memcmp(first+i,second+i,3)) ++count;
	return count;
}

/* Check the complete screen, including the linked room edge, foreground,
 * and untouched HUD. Compare against the original pixel at the same
 * position so a translated frame cannot pass a color-only check. */
static void check_flash_pixels(SDL_Surface *clean, int color, int mix) {
	SDL_Surface *screen = onscreen_surface_;
	rgb_type colors[256];
	read_palette_256(colors);
	int rgb[] = {colors[color].r*4,colors[color].g*4,colors[color].b*4};
	bool vignette = uses_sands_time() && color == color_12_brightred;
	int changed = 0;
	for (int y = 0; y < 400; ++y) {
		const byte *a = (byte *)clean->pixels + y * clean->pitch;
		const byte *b = (byte *)screen->pixels + y * screen->pitch;
		for (int x = 0; x < 640; ++x, a += 3, b += 3) {
			if (enable_flash && vignette && y < 384) {
				if (x>=112 && x<528 && y>=80 && y<304) assert(!memcmp(a,b,3));
				if ((x<8 || x>=632) && (y<8 || y>=376)) assert(b[0]>b[1] && b[0]>b[2]);
				if (memcmp(a,b,3)) ++changed;
				continue;
			}
			int alpha = 0;
			if (enable_flash && y < 384) {
				if (uses_sands_time()) alpha = mix;
				else if (!a[0] && !a[1] && !a[2]) alpha = 16;
			}
			for (int c = 0; c < 3; ++c)
				assert(b[c] == (a[c]*(16-alpha) + rgb[c]*alpha + 8)/16);
			if (memcmp(a,b,3)) ++changed;
		}
	}
	if (enable_flash && vignette) assert(changed > 640*100 && changed < 640*240);
	else if (enable_flash && uses_sands_time()) assert(changed > 640*380);
	else if (enable_flash) assert(changed > 0);
	else assert(!changed);
}

static void check_hurt_flash(void) {
	SDL_Surface *screen = onscreen_surface_;
	assert(screen->format->format == SDL_PIXELFORMAT_RGB24 && screen->h == 400);
	assert(!flash_time && hitp_delta < 0);
	for (int flipped = 0; flipped < 2; ++flipped) {
		upside_down = flipped;
		/* Build the reference with the original dirty-copy interface. */
		if (flipped) flip_screen(offscreen_surface);
		copy_screen_rect(&rect_top);
		if (flipped) flip_screen(offscreen_surface);
		SDL_Surface *clean = SDL_ConvertSurface(screen, screen->format, 0);
		assert(clean);
		assert(flash_if_hurt());
		check_flash_pixels(clean, color_12_brightred, 0);
		remove_flash_if_hurt();
		assert(!memcmp(clean->pixels,screen->pixels,screen->pitch * screen->h));

		/* Repeated potion, feather, yellow and victory flashes must
		 * never accumulate, recolor the HUD, or displace the scene. */
		const byte colors[] = {color_4_red, color_2_green, color_14_brightyellow, color_15_brightwhite};
		for (int i = 0; i < COUNT(colors); ++i) {
			for (int pulse = 0; pulse < 2; ++pulse) {
				set_bg_attr(0, colors[i]);
				check_flash_pixels(clean, colors[i], i == 3 ? 4 : 5);
			}
			remove_flash();
			assert(!memcmp(clean->pixels,screen->pixels,screen->pitch * screen->h));
		}
		/* Modal messages, key binding and replay naming share this path. */
		draw_message_frame();
		assert(memcmp(clean->pixels,screen->pixels,screen->pitch * screen->h));
		assert(!memcmp(first, offscreen_surface->pixels, sizeof(first)));
		present_gameplay_room();
		assert(!memcmp(clean->pixels,screen->pixels,screen->pitch * screen->h));
		rect_type combat_area = {68, 100, 130, 220};
		if (flipped) flip_screen(offscreen_surface);
		copy_screen_rect(&combat_area);
		if (flipped) flip_screen(offscreen_surface);
		assert(!memcmp(clean->pixels,screen->pixels,screen->pitch * screen->h));
		assert(!memcmp(first, offscreen_surface->pixels, sizeof(first)));
		printf("PASS flashes, dialog and partial redraw %s L%d flipped=%d enabled=%d\n",
		       graphics_pack_name,current_level,flipped,enable_flash);
		SDL_FreeSurface(clean);
	}
	upside_down = 0;
	present_gameplay_room();
}

/* Run the real acquisition script. The lightning must follow the steel,
 * invert with the room and fade without advancing the game clock. */
static void check_pickup(int id) {
	scene(id);
	Guard.direction = dir_56_none;
	Kid.sword = sword_0_sheathed;
	have_sword = 0;
	pickup_obj_type = -1;
	loadkid();
	seqtbl_offset_char(seq_91_get_sword);
	byte previous_flash = enable_flash;
	int gain[8];
	SDL_Surface *screen = onscreen_surface_;
	for (int t=0; t<8; ++t) {
		sands_fx_step();
		play_seq();
		savekid();
		render(first,NULL,0,false);
		assert(have_sword && flash_color==color_14_brightyellow && flash_time==8-t);
		dword seed = random_seed;
		SDL_Surface *base = SDL_ConvertSurface(screen,screen->format,0);
		assert(base);
		int bytes = screen->pitch * screen->h;
		enable_flash = 0;
		set_bg_attr(0,flash_color);
		assert(!memcmp(base->pixels,screen->pixels,bytes));
		enable_flash = 1;
		set_bg_attr(0,flash_color);
		memcpy(second,screen->pixels,sizeof(second));
		assert(!memcmp((byte *)base->pixels+sizeof(second),(byte *)screen->pixels+sizeof(second),bytes-sizeof(second)));
		gain[t] = 0;
		for (size_t i=0; i<sizeof(second); i+=3) {
			const byte *old = (byte *)base->pixels+i;
			assert(second[i]>=old[0] && second[i+1]>=old[1] && second[i+2]>=old[2]);
			gain[t] += second[i+2]-old[2];
		}
		if (!t) {
			SDL_Point tip;
			assert(sands_pickup_tip(&tip));
			assert(tip.x>0 && tip.x<640 && tip.y>0 && tip.y<384);
			const byte *p = second + tip.y*screen->pitch + tip.x*3;
			assert(p[0]>240 && p[1]>240 && p[2]>240);
		}
		upside_down=1;
		set_bg_attr(0,flash_color);
		for (int y=0; y<384; ++y)
			assert(!memcmp(second+y*screen->pitch,(byte *)screen->pixels+(383-y)*screen->pitch,screen->pitch));
		upside_down=0;
		remove_flash_if_hurt();
		assert(!memcmp(base->pixels,screen->pixels,bytes));
		assert(!memcmp(first,offscreen_surface->pixels,sizeof(first)));
		assert(random_seed==seed && flash_time==7-t);
		SDL_FreeSurface(base);
		loadkid();
	}
	assert(gain[0]>gain[2] && gain[2]>gain[1]);
	for (int t=3;t<8;++t) assert(gain[t]<gain[t-1]);
	enable_flash = previous_flash;
	pickup_obj_type = 0;
	printf("PASS pickup L%d face=%d, eight flash phases, inversion and cleanup\n",id,face);
}

static void check_sands_poses(void) {
	for (int carried=0; carried<=1; ++carried) {
		const char *folder = carried ? "KIDSHEATH" : "KID";
		for (int pose=0; pose<2; ++pose) {
			int rid=pose ? 611 : 425;
			int size;
			SDL_Surface *s = load_image_from_pak(folder,rid);
			byte *raw = load_data_from_pak(folder,rid,"png",&size);
			assert(s && raw && size >= s->w*s->h);
			const byte *source = raw+size-s->w*s->h;
			short ox,oy;
			assert(get_native_image_origin(s,&ox,&oy));
			if (rid==425) {
				assert(ox==(carried?-17:-15) && oy==55);
				// A1 keeps the rear arm hidden, with one clean reach above the head.
				int trim = -15-ox;
				Uint32 crc = 0;
				for (int y=0; y<23; ++y) {
					const byte *row = (byte*)s->pixels+y*s->pitch;
					crc = SDL_crc32(crc, row, s->w);
					if (y<14) for (int x=52; x<67; ++x) assert(!row[x-trim]);
				}
				// Check the reviewed hand, shoulder and face in both indexed palettes.
				assert(crc==(carried ? 0x5320c721u : 0x6f3519f1u));
			} else {
				assert(ox==3 && oy==82);
				for (int y=0; y<18; ++y) for (int x=0; x<s->w; ++x) {
					byte k=((byte*)s->pixels)[y*s->pitch+x];
					byte original=source[y*s->w+x];
					if (x<22 || x>32 || y<4 || y>13) assert(k==original);
					assert(!!k==!!original);
					if (x>=24 && x<=29 && y>=5 && y<=9)
						assert(k && s->format->palette->colors[k].b<100);
				}
			}
			SDL_FreeSurface(s);
			free(raw);
		}
	}
	puts("PASS Sands A1 jump reach, shoulder, head, hair shading and overhead blade in both body sets");
}

static void check_steel(void) {
	for (int i=0;i<36;i++) {
		int rid=i<34 ? 701+i : 160+i-34, size=0;
		SDL_Surface *s=load_image_from_pak("PRINCE",rid);
		byte *raw=load_data_from_pak("PRINCE",rid,"png",&size);
		assert(s && raw && size>=s->w*s->h);
		byte *mask=raw+size-s->w*s->h;
		int silver=0, highlight=0;
		for(int y=0;y<s->h;y++) for(int x=0;x<s->w;x++) {
			byte index=((byte*)s->pixels)[y*s->pitch+x];
			// Independent lower contour by column, from the guard tip
			// through the last column before the gold fittings.
			static const byte edge[] = {1,3,4,5,5,6,6,7,7,8,8,8,8,9,9,9,9,9,9,9,9,9,9,9,9,10,10,10};
			bool below = rid==704 && x<COUNT(edge) && y>edge[x];
			assert(!!index==(!below && mask[y*s->w+x]));
			if (rid==704 && x<COUNT(edge) && y==edge[x]) assert(index);
			if(!index) continue;
			SDL_Color c=s->format->palette->colors[index];
			assert(c.r || c.g || c.b);
			silver+=c.b>c.r && c.b>130;
			highlight+=c.b>=240 && c.g>=230;
		}
		assert(silver && highlight);
		SDL_FreeSurface(s); free(raw);
	}
	puts("PASS 36 Sands swords, clean guard edge, reflective steel and no opaque black");
}

// Compare lit pixels with the same unlit pose, testing opaque body pixels
// on both sides of the clash. The wall spill alone cannot satisfy this.
static void check_body_light(const byte *flash) {
	int bodies=0;
	for (int i=0;i<objtable_count;i++) {
		objtable_type *o=&objtable[i];
		if (o->obj_type!=0 && o->obj_type!=2) continue;
		SDL_Surface *s=get_image(o->chtab_id,o->id);
		short ox,oy;
		assert(s && get_native_image_origin(s,&ox,&oy));
		int ax=2*calc_screen_x_coord(o->xh*8+o->xl)+o->render_dx;
		int ay=2*o->y+o->render_dy-oy;
		int lit=0;
		for(int y=0;y<s->h;y++) for(int x=0;x<s->w;x++) {
			if (!((byte*)s->pixels)[y*s->pitch+x]) continue;
			int u=ax+(o->direction==dir_0_right ? ox-x : x-ox), v=ay+y;
			if (u<0 || u>=640 || v<0 || v>=384 || abs(u-320)<25) continue;
			int p=(640*v+u)*3;
			if (flash[p]+flash[p+1]>second[p]+second[p+1]+24) lit++;
		}
		printf("parry lit %d anchor %d %d count %d\n",o->obj_type,ax,ay,lit);
		assert(lit>35);
		bodies++;
	}
	assert(bodies==2);
}

static void combat(int id, const char *name, bool parry, bool lethal, bool enemy) {
	scene(id);
	if (id == 3) Guard.charid = charid_4_skeleton;
	if (id == 12) Guard.charid = charid_1_shadow;
	char_type *victim = enemy ? &Kid : &Guard;
	if (enemy) Guard.frame = frame_154_poking;
	victim->frame = parry ? frame_150_parry : frame_158_stand_with_sword;
	if (lethal) guardhp_curr = 1;
	sands_fx_step();
	check_sword_hurting();
	check_sword_hurt();
	do_delta_hp();
	if (id == 12) assert(hitp_delta == -1 && hitp_curr == guardhp_curr);
	if (parry) assert(victim->frame == frame_161_parry && !guardhp_delta && !hitp_delta);
	else if (id == 3) assert(!guardhp_delta);
	else assert((enemy?hitp_delta:guardhp_delta)<0);
	render(first,name,0,false);
	static byte flash[sizeof(first)];
	if (parry && uses_sands_time()) memcpy(flash,first,sizeof(first));
	if (enemy && !parry && uses_mac_native_full()) check_hurt_flash();
	int stars = 0;
	for (int i=0;i<objtable_count;i++) stars += objtable[i].obj_type == 5;
	assert(stars == (!parry && !uses_sands_time()));
	render(second,NULL,0,false);
	assert(!differences());
	int hp = hitp_delta, ghp = guardhp_delta;
	guardhp_delta = hitp_delta = 0;
	for (int t=1;t<=8;++t) {
		sands_fx_step();
		render(second,name,t,true);
		if (t == 1) {
			printf("%s %d %d changes %d\n",name,id,face,differences());
			if (parry) assert(uses_sands_time() ? differences()>500 : differences()==0);
			else assert(differences()>0);
		}
		render(first,NULL,0,false);
		if (differences()) printf("incremental %s %d %d\n",name,t,differences());
		assert(!differences());
	}
	sands_fx_reset();
	render(second,NULL,0,false);
	assert((differences()>0) == (lethal && uses_sands_time()));
	baseline = true;
	if (lethal) render(second,name,8,false);
	hitp_delta = hp;
	guardhp_delta = ghp;
	render(second,name,0,false);
	if (parry && uses_sands_time()) check_body_light(flash);
	baseline = false;
}

static void compare_event(const char *name, int frame) {
	render(first,name,frame,false);
	sands_fx_reset();
	baseline = true;
	render(second,name,frame,false);
	baseline = false;
	int n = differences();
	printf("%s %d %d %d pixels %d\n",name,current_level,face,frame,n);
	assert(n > 0);
}

static void isolation(void) {
	scene(1);
	// A raised blade alone is not a block. Damage outside sword combat
	// must keep the original splash, even with the Sands clock running.
	Guard.frame = frame_150_parry;
	Kid.frame = frame_158_stand_with_sword;
	sands_fx_step();
	check_sword_hurting();
	render(first,NULL,0,false);
	sands_fx_reset();
	render(second,NULL,0,false);
	assert(!differences());
	sands_fx_step();
	hitp_delta = -1;
	render(first,NULL,0,false);
	assert(objtable_count >= 2 && objtable[1].obj_type == 5);
	hitp_delta = 0;
	sands_fx_tile(2,14,tiles_13_mirror);
	render(first,NULL,0,false);
	assert(!differences());
	sands_fx_tile(1,14,tiles_13_mirror);
	render(first,NULL,0,false);
	assert(differences());
	redraw_screen(1);
	render(first,NULL,0,false);
	assert(!differences());
	// A fresh impact next to each viewport edge must restore the whole room.
	for (int i=0;i<2;++i) {
		Kid.x = i ? 193 : 58;
		Guard.x = Kid.x + 10;
		Kid.frame = frame_154_poking;
		sands_fx_step();
		check_sword_hurting();
		render(first,NULL,0,false);
		for (int t=0;t<5;++t) {
			sands_fx_step();
			render(first,NULL,0,true);
		}
		sands_fx_reset();
		render(second,NULL,0,false);
		assert(!differences());
		Guard.frame = frame_150_parry;
	}
}

static void scenery(int id) {
	scene(id);
	Guard.direction = dir_56_none;
	Kid.sword = sword_0_sheathed;
	Kid.frame = frame_15_stand;
	sands_fx_step();
	sands_fx_land(&Kid,26);
	render(first,NULL,0,false);
	sands_fx_step();
	compare_event("landing",1);
	sands_fx_step();
	Kid.frame = frame_54_runturn;
	sands_fx_movement();
	compare_event("skid",0);
	Kid.frame = frame_205_drink;
	for (int i=1;i<=6;++i) {
		sands_fx_step();
		loadkid();
		sands_fx_drink(i);
		render(first,NULL,0,false);
		sands_fx_step();
		compare_event("drink",i);
	}
	if (id == 1) {
		level.fg[4] = tiles_1_floor;
		Kid.x=120;
		Kid.frame=frame_107_fall_land_1;
		assert(sands_wet_floor(288,1));
		sands_fx_step();
		sands_fx_land(&Kid,20);
		render(first,NULL,0,false);
		sands_fx_step();
		compare_event("water",1);
		level.fg[4] = tiles_0_empty;
	}
	Kid.x = 106;
	Kid.frame = frame_7_run;
	sands_fx_step();
	compare_event("flame",0);
	Kid.x = 130;
	for (int i=207;i<=240;++i) {
		if (i>210 && i<233) continue;
		Kid.frame = i;
		Kid.sword = i<=210 ? sword_2_drawn : sword_0_sheathed;
		sands_fx_step();
		render(first,"glint",i,false);
		sands_fx_reset();
		baseline = true;
		render(second,"glint",i,false);
		baseline = false;
		printf("glint %d %d %d pixels %d\n",id,face,i,differences());
		assert(i < 209 ? differences()==0 : differences()>0);
	}
	Kid.frame = frame_15_stand;
	Kid.x = 96;
	int tile[] = {tiles_11_loose,tiles_4_gate,tiles_13_mirror,tiles_18_chomper};
	const char *names[] = {"loose","gate","mirror","chomper"};
	for (int i=0;i<4;++i) {
		int pos = i==0 ? 4 : 14;
		level.fg[pos] = tile[i];
		level.bg[pos] = i==3 ? 2 : 0;
		sands_fx_step();
		if (i==0) {
			trob.room = 1; trob.tilepos = pos; trob.type = 0;
			curr_modifier = custom->loose_floor_delay-4;
			animate_loose();
		} else if (i==1) {
			trob.room = 1; trob.tilepos = pos; trob.type = 3;
			curr_modifier = 1;
			animate_door();
		} else if (i==2) sands_fx_tile(1,pos,tiles_13_mirror);
		sands_fx_step();
		sands_fx_step();
		compare_event(names[i],2);
		level.fg[pos] = i==0 ? tiles_0_empty : tiles_1_floor;
		level.bg[pos] = 0;
	}
}

void __wrap_check_quick_op(void) {
	setbuf(stdout,NULL);
	if (uses_sands_time()) { check_sands_poses(); check_steel(); isolation(); }
	for (face=0;face<=1;++face) {
		dynamic_character_shadows = enable_flash = face;
		for (int id=1; id<=4; id+=3) {
			if (uses_sands_time()) { check_pickup(id); scenery(id); }
			combat(id,"hit",false,false,false);
			combat(id,"parry",true,false,false);
			if (uses_mac_native_full()) combat(id,"hurt",false,false,true);
			if (!uses_mac_native_full()) break;
			if (!uses_sands_time()) continue;
			combat(id,"counter",true,false,true);
			combat(id,"fatal",false,true,false);
		}
		if (!uses_mac_native_full()) break;
		if (!uses_sands_time()) continue;
		combat(3,"skeleton",false,false,false);
		combat(12,"shadow",false,false,false);
	}
	printf("PASS %s\n",graphics_pack_name);
	exit(0);
}
