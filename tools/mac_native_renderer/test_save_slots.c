// SPDX-License-Identifier: GPL-3.0-or-later
// Link-time hooks exercise the real menu and game without touching user data.
#include "common.h"
#include "save_slots.h"
#include "exploration.h"
#include <assert.h>
#include <unistd.h>

void __real_check_quick_op(void);
int __real_process_key(void);
static const int* keys;
static const char* capture;
extern int drawn_menu;

int __wrap_process_key(void) {
	if (!keys) return __real_process_key();
	int key = *keys++;
	assert(key >= 0);
	if (key == 999) {
		assert(drawn_menu == 2);
		assert(IMG_SavePNG(overlay_surface, capture) == 0);
		return 0;
	}
	return key_test_paused_menu(key);
}

static void menu(const int* input, int expected) {
	keys = input;
	is_menu_shown = is_paused = 1;
	draw_menu();
	keys = NULL;
	assert(pending_slot == expected);
	is_menu_shown = is_paused = 0;
}

#define DOWN SDL_SCANCODE_DOWN
#define ENTER SDL_SCANCODE_RETURN
#define BACK SDL_SCANCODE_ESCAPE

void __wrap_check_quick_op(void) {
	if (check_param("continue=")) {
		assert(pending_slot == -5);
		__real_check_quick_op();
		assert(rem_min == 35 && rem_tick == 240 && current_level == atoi(getenv("SAVE_TEST_LEVEL")));
		puts("PASS: fresh engine Continue");
		exit(0);
	}
	assert(current_level == atoi(getenv("SAVE_TEST_LEVEL")) && !pending_slot);
	redraw_screen(0);
	copy_screen_rect(&rect_top);
	SaveSlot s;
	need_quick_save = 1;
	__real_check_quick_op();
	assert(!need_quick_save);
	int old_min = rem_min;
	for (int i = 1; i <= SLOT_COUNT; ++i) {
		assert(manual_slot_read(i, &s) == 0);
		rem_min = 30+i;
		rem_tick = 240;
		menu((int[]){0,DOWN,ENTER,0,ENTER,-1}, i);
		__real_check_quick_op();
		assert(manual_slot_read(i, &s) == 1 && s.sequence == i);
		assert(s.seconds == (29+i)*60+20 && s.health == hitp_curr);
		int nonzero = 0;
		for (int j = 0; j < sizeof(s.preview); j++) nonzero += !!s.preview[j];
		assert(nonzero > 1000);
	}
	// Reproduce the prior format with its zero-filled state tail.
	assert(manual_slot_read(1,&s)==1 && s.mode==MODE_CUSTOM);
	s.version=1;
	memset(s.state+s.length,0,sizeof(s.state)-s.length);
	s.checksum=slot_checksum(&s);
	FILE* old=fopen("PPR-SLOT-1.SAV","wb");
	assert(old && fwrite(&s,sizeof(s),1,old)==1 && !fclose(old));
	memset(explored.rooms,MAP_VISITED,sizeof(explored.rooms));
	pending_slot=-1;
	__real_check_quick_op();
	assert(rem_min==31 && active_mode==MODE_CUSTOM);
	for (int i=0;i<ROOMCOUNT;i++) assert(explored.rooms[i]==(i==Kid.room-1?MAP_VISITED:0));
	capture = getenv("SLOT_CAPTURE");
	menu((int[]){0,DOWN,ENTER,0,ENTER,0,999,BACK,BACK,BACK,-1}, 0);
	assert(manual_slot_read(6,&s) == 1 && s.sequence == 6);
	menu((int[]){0,DOWN,ENTER,0,ENTER,0,ENTER,-1}, 6);
	__real_check_quick_op();
	assert(manual_slot_read(6,&s) == 1 && s.sequence == 7);
	menu((int[]){0,DOWN,DOWN,ENTER,0,SDL_SCANCODE_LEFT,ENTER,-1}, -5);
	__real_check_quick_op();
	assert(rem_min == 35 && rem_tick == 240);
	assert(getenv("SDLPOP_SAVE_PATH") && getenv("SAVE_TEST_LEVEL"));
	FILE* f = fopen("PPR-SLOT-6.SAV","wb");
	assert(f); fputs("short",f); fclose(f);
	assert(manual_slot_read(6,&s) == -1);
	pending_slot = -6;
	__real_check_quick_op();
	assert(rem_min == 35 && rem_tick == 240);
	enable_quicksave_penalty = 0;
	need_quick_load = 1;
	__real_check_quick_op();
	assert(rem_min == old_min);
	// Custom quicksaves previously ended immediately after quick_process.
	const char *path="QUICKSAVE.SAV";
	struct stat st;
	assert(!stat(path,&st) && st.st_size>sizeof(Exploration)+4);
	assert(!truncate(path,st.st_size-sizeof(Exploration)-4));
	memset(explored.rooms,MAP_VISITED,sizeof(explored.rooms));
	rem_min=1;
	need_quick_load=1;
	__real_check_quick_op();
	assert(rem_min==old_min && active_mode==MODE_CUSTOM);
	for (int i=0;i<ROOMCOUNT;i++) assert(explored.rooms[i]==(i==Kid.room-1?MAP_VISITED:0));
	puts("PASS: six slots, thumbnails, overwrite/cancel, load, damaged file, legacy quicksave");
	exit(0);
}
