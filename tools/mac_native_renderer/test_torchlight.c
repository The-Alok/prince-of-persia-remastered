// SPDX-License-Identifier: GPL-3.0-or-later
#include "common.h"
#include "pak.h"
#include <assert.h>

static void capture(const char *name) {
	char path[1024];
	snprintf(path,sizeof(path),"%s/%s-%d-%s.png",getenv("LIGHT_OUTPUT"),graphics_pack_name,current_level,name);
	assert(!IMG_SavePNG(get_final_surface(),path));
}

void __real_check_quick_op(void);
void __wrap_check_quick_op(void) {
	// Optional fixed-seed footage from the normal game loop.
	if (getenv("PARTICLE_FRAMES")) {
		static int frame;
		warm_torchlight=ambient_lighting=dust_and_embers=drips_and_sunbeams=1;
		__real_check_quick_op();
		if (frame>=2) {
			char path[1024];
			snprintf(path,sizeof(path),"%s/%04d.png",getenv("PARTICLE_FRAMES"),frame-2);
			assert(!IMG_SavePNG(get_final_surface(),path));
		}
		if (++frame==74) exit(0);
		return;
	}
	assert(!strcmp(graphics_pack_name,getenv("LIGHT_PACK")));
	assert(warm_torchlight && !ambient_lighting && dust_and_embers && drips_and_sunbeams && enable_fade && enable_flash);
	warm_torchlight=dust_and_embers=drips_and_sunbeams=0;
	SDL_Surface *src=onscreen_surface_, *dst=merged_surface;
	assert(src->w==640 && src->h==400 && dst->pitch==src->pitch);
	size_t size=src->pitch*400,scene=src->pitch*384;
	byte *original=malloc(size),*lit=malloc(size);
	assert(original && lit);
	dword seed=random_seed;
	level_type snapshot=level;
	update_screen();
	assert(get_final_surface()==src);
	memcpy(original,src->pixels,size);
	capture("original");
	warm_torchlight=1;
	update_screen();
	assert(get_final_surface()==dst);
	capture("warm");
	memcpy(lit,dst->pixels,size);
	assert(memcmp(original,lit,scene));
	assert(!memcmp(original+scene,lit+scene,size-scene));
	update_screen();
	assert(!memcmp(lit,dst->pixels,size));
	assert(!memcmp(original,src->pixels,size));
	assert(seed==random_seed && !memcmp(&level,&snapshot,sizeof(level)));
	warm_torchlight=0;
	update_screen();
	assert(!memcmp(get_final_surface()->pixels,original,size));

	ambient_lighting=1;
	update_screen();
	assert(get_final_surface()==dst);
	capture("ambient");
	assert(memcmp(original,dst->pixels,scene) && memcmp(lit,dst->pixels,scene));
	assert(!memcmp(original+scene,(byte*)dst->pixels+scene,size-scene));
	warm_torchlight=1;
	update_screen();
	capture("combined");
	assert(memcmp(lit,dst->pixels,scene));
	ambient_lighting=0;
	update_screen();
	assert(!memcmp(lit,dst->pixels,size));
	ambient_lighting=1;
	update_screen();
	memcpy(lit,dst->pixels,size);
	update_screen();
	assert(!memcmp(lit,dst->pixels,size));
	assert(!memcmp(original,src->pixels,size));
	assert(!memcmp(original+scene,lit+scene,size-scene));
	assert(seed==random_seed && !memcmp(&level,&snapshot,sizeof(level)));
	dust_and_embers=1;
	update_screen();
	capture("particles");
	drips_and_sunbeams=1;
	// Level 1 starts in room 1, with a drop in flight on frame 54.
	if (current_level==1) for (int i=0;i<54;i++) advance_room_particles();
	update_screen();
	capture("weather");
	drips_and_sunbeams=0;
	assert(memcmp(lit,dst->pixels,scene));
	assert(!memcmp(original+scene,(byte*)dst->pixels+scene,size-scene));
	dust_and_embers=0;
	update_screen();
	assert(!memcmp(lit,dst->pixels,size));
	ambient_lighting=warm_torchlight=0;
	update_screen();
	assert(get_final_surface()==src && !memcmp(original,src->pixels,size));
	warm_torchlight=1;

	// Weather alone on actual dungeon and palace entry frames.
	warm_torchlight=0;
	drips_and_sunbeams=1;
	update_screen();
	assert(get_final_surface()==dst && memcmp(original,dst->pixels,scene));
	assert(!memcmp(original+scene,(byte*)dst->pixels+scene,size-scene));
	memcpy(lit,dst->pixels,size);
	is_paused=1;
	advance_room_particles();
	is_paused=0;
	assert(compose_room_lighting(src,dst) && !memcmp(lit,dst->pixels,size));
	assert(!memcmp(original,src->pixels,size) && !memcmp(&level,&snapshot,sizeof(level)));
	// The game flips the underlying room separately. Isolate the effect.
	SDL_FillRect(src,NULL,0);
	assert(compose_room_lighting(src,dst));
	memcpy(lit,dst->pixels,size);
	upside_down=1;
	assert(compose_room_lighting(src,dst));
	for (int y=0;y<384;y++)
		assert(!memcmp(lit+y*src->pitch,(byte*)dst->pixels+(383-y)*dst->pitch,src->pitch));
	upside_down=0;
	drips_and_sunbeams=0;
	warm_torchlight=1;

	// A fixed black frame isolates the light field from the sprite animation.
	SDL_FillRect(src,NULL,0);
	memset(level.fg,0,sizeof(level.fg));
	memset(level.bg,0,sizeof(level.bg));
	drawn_room=1;
	level.roomlinks[0].left=2;
	assert(!compose_room_lighting(src,dst));
	level.fg[9]=tiles_19_torch; // rendered in the next room
	assert(!compose_room_lighting(src,dst));
	level.fg[39]=tiles_30_torch_with_debris; // linked left room
	enable_flash=1;
	assert(compose_room_lighting(src,dst));
	memcpy(lit,dst->pixels,size);
	int brightest=0,bx=0,by=0;
	for (int y=0;y<384;y++) for (int x=0;x<640;x++) {
		byte *p=lit+y*src->pitch+3*x;
		assert(p[0]>=p[1] && p[1]>=p[2]);
		if (p[0]>brightest) { brightest=p[0];bx=x;by=y; }
		if (x>190 || y>190) assert(!p[0]);
	}
	assert(brightest>65 && bx<55 && by<55);
	upside_down=1;
	assert(compose_room_lighting(src,dst));
	for (int y=0;y<384;y++)
		assert(!memcmp(lit+y*src->pitch,(byte*)dst->pixels+(383-y)*dst->pitch,src->pitch));
	upside_down=0;
	level.bg[39]=2;
	assert(compose_room_lighting(src,dst) && memcmp(lit,dst->pixels,scene));
	enable_flash=0;
	assert(compose_room_lighting(src,dst));
	memcpy(lit,dst->pixels,size);
	for (int i=0;i<9;i++) {
		level.bg[39]=i;
		assert(compose_room_lighting(src,dst) && !memcmp(lit,dst->pixels,size));
	}
	is_cutscene=1;
	assert(!compose_room_lighting(src,dst));
	is_cutscene=0;
	is_global_fading=1;
	assert(!compose_room_lighting(src,dst));
	is_global_fading=0;
	level.bg[39]=9;
	assert(!compose_room_lighting(src,dst));
	// Geometry changes in a room without torches must invalidate the grid.
	warm_torchlight=0;
	ambient_lighting=1;
	memset(level.fg,0,sizeof(level.fg));
	memset(level.bg,0,sizeof(level.bg));
	SDL_FillRect(src,NULL,SDL_MapRGB(src->format,120,120,120));
	assert(compose_room_lighting(src,dst));
	memcpy(original,dst->pixels,size);
	byte *center=original+192*dst->pitch+320*3;
	if (custom->tbl_level_type[current_level]) assert(center[0]>center[1] && center[1]>center[2]);
	else assert(center[0]<center[1] && center[1]<center[2]);
	// The adjacent wall casts shade into this room without changing distant pixels.
	level.fg[39]=tiles_20_wall;
	assert(compose_room_lighting(src,dst));
	int edge=60*dst->pitch;
	assert(((byte*)dst->pixels)[edge]<original[edge]);
	assert(((byte*)dst->pixels)[edge+320*3]==original[edge+320*3]);
	level.fg[39]=tiles_0_empty;
	if (custom->tbl_level_type[current_level]) {
		level.fg[4]=tiles_23_balcony_left;
		assert(compose_room_lighting(src,dst));
		int window=52*dst->pitch+288*3;
		assert(((byte*)dst->pixels)[window]>original[window]);
	}
	level.fg[4]=tiles_11_loose;
	assert(compose_room_lighting(src,dst));
	int sample=135*dst->pitch+288*3;
	assert(((byte*)dst->pixels)[sample]<original[sample]);
	level.fg[4]=tiles_0_empty;
	assert(compose_room_lighting(src,dst) && !memcmp(original,dst->pixels,size));
	level.fg[4]=tiles_20_wall;
	assert(compose_room_lighting(src,dst));
	memcpy(lit,dst->pixels,size);
#ifdef USE_FAKE_TILES
	level.fg[4]=tiles_0_empty;
	level.bg[4]=5;
	assert(compose_room_lighting(src,dst) && !memcmp(lit,dst->pixels,size));
	level.fg[4]=tiles_20_wall;
	level.bg[4]=0x60;
	assert(compose_room_lighting(src,dst) && !memcmp(original,dst->pixels,size));
	level.bg[4]=0;
#endif
	upside_down=1;
	assert(compose_room_lighting(src,dst));
	for (int y=0;y<384;y++)
		assert(!memcmp(lit+y*src->pitch,(byte*)dst->pixels+(383-y)*dst->pitch,src->pitch));
	upside_down=0;
	is_cutscene=1; assert(!compose_room_lighting(src,dst)); is_cutscene=0;
	is_global_fading=1; assert(!compose_room_lighting(src,dst)); is_global_fading=0;
	is_blind_mode=1; assert(!compose_room_lighting(src,dst)); is_blind_mode=0;
	assert(seed==random_seed);
	// Particles alone, no torch glow or ambient pass. Verify motion and
	// redraw invariance on an empty room before adding a linked flame.
	ambient_lighting=0;
	dust_and_embers=1;
	memset(level.fg,0,sizeof(level.fg));
	memset(level.bg,0,sizeof(level.bg));
	SDL_FillRect(src,NULL,0);
	assert(compose_room_lighting(src,dst));
	memcpy(original,dst->pixels,size);
	assert(memcmp(original,src->pixels,scene));
	is_paused=1;
	advance_room_particles();
	assert(compose_room_lighting(src,dst) && !memcmp(original,dst->pixels,size));
	is_paused=0;
	advance_room_particles();
	assert(compose_room_lighting(src,dst) && memcmp(original,dst->pixels,scene));
	memcpy(lit,dst->pixels,size);
	upside_down=1;
	assert(compose_room_lighting(src,dst));
	for (int y=0;y<384;y++)
		assert(!memcmp(lit+y*src->pitch,(byte*)dst->pixels+(383-y)*dst->pitch,src->pitch));
	upside_down=0;
	int sparks=0;
	Kid.room=Guard.room=0;
	for (int i=0;i<40;i++) {
		level.fg[49]=tiles_0_empty;
		assert(compose_room_lighting(src,dst));
		memcpy(original,dst->pixels,size);
		level.fg[49]=tiles_30_torch_with_debris;
		assert(compose_room_lighting(src,dst));
		for (int y=0;y<400;y++) for (int x=0;x<640;x++) {
			int k=y*dst->pitch+3*x;
			if (((byte*)dst->pixels)[k]!=original[k]) {
				assert(x<64 && y>85 && y<160);
				sparks++;
			}
		}
		// Move each actor over the linked flame at physical (32, 164).
		char_type *actor=i%2 ? &Kid : &Guard;
		actor->room=1;
		actor->direction=dir_0_right;
		actor->x=65;
		actor->y=82;
		assert(compose_room_lighting(src,dst));
		for (int y=60;y<160;y++)
			assert(!memcmp((byte*)dst->pixels+y*dst->pitch,(byte*)src->pixels+y*src->pitch,64*3));
		actor->room=0;
		advance_room_particles();
	}
	assert(sparks>0);
	memset(level.fg,tiles_20_wall,sizeof(level.fg));
	assert(compose_room_lighting(src,dst) && !memcmp(src->pixels,dst->pixels,size));
	dust_and_embers=0;
	drips_and_sunbeams=1;
	assert(compose_room_lighting(src,dst) && !memcmp(src->pixels,dst->pixels,size));
	memset(level.fg,0,sizeof(level.fg));
	memset(level.bg,0,sizeof(level.bg));
	if (current_level==1) {
		level.fg[3]=level.fg[23]=tiles_1_floor;
		int active=0;
		for (int i=0;i<98;i++) {
			assert(compose_room_lighting(src,dst));
			if (memcmp(src->pixels,dst->pixels,size)) active++;
			advance_room_particles();
		}
		assert(active==26);
		level.fg[13]=tiles_20_wall;
		level.fg[23]=tiles_0_empty;
		assert(compose_room_lighting(src,dst) && !memcmp(src->pixels,dst->pixels,size));
	} else if (!sands_is_palace_scene()) {
		assert(compose_room_lighting(src,dst) && !memcmp(src->pixels,dst->pixels,size));
		level.bg[39]=3;
		level.fg[11]=level.fg[12]=tiles_1_floor;
		assert(compose_room_lighting(src,dst) && memcmp(src->pixels,dst->pixels,scene));
		int floor_y = 230 + (uses_mac_native_full() ? 6 : 0);
		assert(!memcmp((byte*)dst->pixels+floor_y*dst->pitch,(byte*)src->pixels+floor_y*src->pitch,(384-floor_y)*src->pitch));
		level.fg[0]=tiles_20_wall;
		assert(compose_room_lighting(src,dst) && !memcmp(src->pixels,dst->pixels,size));
	}
	assert(seed==random_seed);
	free(original);free(lit);
	printf("PASS: %s level %d, linked peak (%d,%d)\n",graphics_pack_name,current_level,bx,by);
	exit(0);
}
