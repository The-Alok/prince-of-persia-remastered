// SPDX-License-Identifier: GPL-3.0-or-later
// Link-time hooks exercise the real menu and game without touching user data.
#include "common.h"
#include "save_slots.h"
#include "exploration.h"
#include "statistics.h"
#include "gamepad.h"
#include <assert.h>
#include <time.h>
#include <unistd.h>

void __real_check_quick_op(void);
int __real_process_key(void);
static const int* keys;
static const char* capture;
extern int drawn_menu;

static void post_key(int code, Uint32 type, int repeat) {
	SDL_Event e; SDL_zero(e); e.type=type;
	e.key.keysym.scancode=code;
	e.key.repeat=repeat;
	assert(SDL_PushEvent(&e)==1);
}

static SDL_Joystick *controller;
static int interrupt_hold;
static Uint32 capture_start;
void __real_SDL_RenderPresent(SDL_Renderer*);
void __wrap_SDL_RenderPresent(SDL_Renderer* r) {
	__real_SDL_RenderPresent(r);
	if (capture_start && SDL_GetTicks()-capture_start>=300) {
		assert(get_final_surface()==merged_surface);
		assert(!IMG_SavePNG(get_final_surface(),getenv("HOLD_CAPTURE")));
		capture_start=0;
	}
	if (!interrupt_hold) return;
	if (interrupt_hold==SDL_WINDOWEVENT) {
		SDL_Event e; SDL_zero(e); e.type=SDL_WINDOWEVENT;
		e.window.event=SDL_WINDOWEVENT_FOCUS_LOST;
		assert(SDL_PushEvent(&e)==1);
	} else if (interrupt_hold==SDL_CONTROLLERBUTTONUP) {
		assert(!SDL_JoystickSetVirtualButton(controller,SDL_CONTROLLER_BUTTON_LEFTSHOULDER,0));
	} else post_key(interrupt_hold,SDL_KEYUP,0);
	interrupt_hold=0;
}

// Pushed SDL mouse events do not update the physical mouse under dummy video.
static int clicking;
Uint32 __real_SDL_GetMouseState(int*,int*);
Uint32 __wrap_SDL_GetMouseState(int *x,int *y) {
	if (!clicking) return __real_SDL_GetMouseState(x,y);
	if (x && y) {
		int w,h;
		SDL_RenderGetLogicalSize(renderer_,&w,&h);
		// Center of Quickload in Save & load, with all four actions visible.
		SDL_RenderLogicalToWindow(renderer_,150*w/640,228*h/400,x,y);
	}
	return SDL_BUTTON_LMASK;
}

enum { CLICK=996, PAD_SELECT, HOLD_ENTER, CAPTURE, CANCEL_ENTER };
int __wrap_process_key(void) {
	if (!keys) return __real_process_key();
	int key = *keys++;
	assert(key >= 0);
	if (key==CLICK) {
		clicking=1;
		SDL_Event e; SDL_zero(e);
		e.type=SDL_MOUSEBUTTONDOWN;
		e.button.button=SDL_BUTTON_LEFT;
		assert(SDL_PushEvent(&e)==1);
		process_events();
		return __real_process_key();
	}
	if (key==PAD_SELECT) {
		assert(!SDL_JoystickSetVirtualButton(controller,SDL_CONTROLLER_BUTTON_A,1));
		process_events();
		return __real_process_key();
	}
	if (key==HOLD_ENTER || key==CANCEL_ENTER) {
		if (key==CANCEL_ENTER) interrupt_hold=SDL_SCANCODE_RETURN;
		post_key(SDL_SCANCODE_RETURN,SDL_KEYDOWN,0);
		process_events();
		return __real_process_key();
	}
	if (key == CAPTURE) {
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

static void test_hold(void) {
	int before=rem_min;
	int f9=SDL_SCANCODE_F9;
	post_key(f9,SDL_KEYDOWN,0);
	post_key(f9,SDL_KEYUP,0);
	process_events();
	__real_process_key();
	assert(!need_quick_load);
	int cancel[]={f9,SDL_WINDOWEVENT};
	for (int i=0;i<2;i++) {
		post_key(f9,SDL_KEYDOWN,0);
		process_events();
		interrupt_hold=cancel[i];
		__real_process_key();
		assert(!interrupt_hold && !need_quick_load && before==rem_min);
		post_key(f9,SDL_KEYUP,0);
		process_events();
	}
	post_key(f9,SDL_KEYDOWN,0);
	process_events();
	Uint32 start=capture_start=SDL_GetTicks();
	__real_process_key();
	assert(need_quick_load && !capture_start && SDL_GetTicks()-start>=750);
	need_quick_load=0;
	post_key(f9,SDL_KEYDOWN,1);
	process_events();
	assert(!read_key());
	post_key(f9,SDL_KEYUP,0);
	process_events();

	int idx=SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER,SDL_CONTROLLER_AXIS_MAX,SDL_CONTROLLER_BUTTON_MAX,0);
	assert(idx>=0);
	controller=SDL_JoystickOpen(idx);
	assert(controller);
	process_events();
	for (int full=0;full<2;full++) {
		assert(!SDL_JoystickSetVirtualButton(controller,SDL_CONTROLLER_BUTTON_LEFTSHOULDER,1));
		process_events();
		interrupt_hold=full?0:SDL_CONTROLLERBUTTONUP;
		__real_process_key();
		assert(!interrupt_hold && need_quick_load==full);
		need_quick_load=0;
	}
	assert(!SDL_JoystickSetVirtualButton(controller,SDL_CONTROLLER_BUTTON_LEFTSHOULDER,0));
	process_events();
	pad_map[LT]=PAD_LOAD;
	assert(!SDL_JoystickSetVirtualAxis(controller,SDL_CONTROLLER_AXIS_TRIGGERLEFT,32767));
	process_events();
	__real_process_key();
	assert(need_quick_load);
	need_quick_load=0;
	assert(!SDL_JoystickSetVirtualAxis(controller,SDL_CONTROLLER_AXIS_TRIGGERLEFT,-32768));
	process_events();
	reset_pad_map();
	menu((int[]){0,DOWN,DOWN,ENTER,0,DOWN,DOWN,DOWN,PAD_SELECT,-1},0);
	assert(need_quick_load);
	need_quick_load=0;
	assert(!SDL_JoystickSetVirtualButton(controller,SDL_CONTROLLER_BUTTON_A,0));
	process_events();
	SDL_JoystickClose(controller);
	assert(!SDL_JoystickDetachVirtual(idx));
	process_events();
	menu((int[]){0,DOWN,DOWN,ENTER,0,CLICK,-1},0);
	assert(need_quick_load);
	clicking=need_quick_load=0;
	menu((int[]){0,DOWN,DOWN,ENTER,0,DOWN,DOWN,DOWN,CANCEL_ENTER,0,BACK,BACK,-1},0);
	assert(!interrupt_hold && !need_quick_load);
	menu((int[]){0,DOWN,DOWN,ENTER,0,DOWN,DOWN,DOWN,HOLD_ENTER,-1},0);
	assert(need_quick_load && before==rem_min);
	post_key(ENTER,SDL_KEYUP,0);
	process_events();
	puts("PASS: F9 tap, release, focus loss, hold, repeat, virtual LB, remapped trigger, pause A, mouse and Enter");
}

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
	time_t start=time(NULL);
	int elapsed=3723*BASE_FPS;
	stats_tick(elapsed);
	is_paused=1;
	stats_tick(BASE_FPS);
	is_paused=0;
	// Custom starts without a level autosave. The second row skips Load game
	// until a readable slot exists, so it must dispatch Quicksave directly.
	assert(!need_quick_save);
	menu((int[]){0,DOWN,DOWN,ENTER,0,DOWN,ENTER,-1}, 0);
	assert(need_quick_save);
	__real_check_quick_op();
	assert(!need_quick_save);
	int old_min = rem_min;
	stats_tick(BASE_FPS);
	for (int i = 1; i <= SLOT_COUNT; ++i) {
		assert(manual_slot_read(i, &s) == 0);
		rem_min = 30+i;
		rem_tick = 240;
		menu((int[]){0,DOWN,DOWN,ENTER,0,ENTER,0,ENTER,-1}, i);
		__real_check_quick_op();
		assert(manual_slot_read(i, &s) == 1 && s.sequence == i);
		assert(s.seconds == (29+i)*60+20 && s.health == hitp_curr);
		SlotTiming t=slot_timing(&s);
		assert(s.version==3 && t.saved_at>=start && t.saved_at<=time(NULL));
		assert(t.played_ticks==elapsed+BASE_FPS);
		int nonzero = 0;
		for (int j = 0; j < sizeof(s.preview); j++) nonzero += !!s.preview[j];
		assert(nonzero > 1000);
	}
	// The previous map-aware version had no timing fields.
	assert(manual_slot_read(2,&s)==1);
	s.version=2;
	memset(s.state+SLOT_TIMING_OFFSET,0,sizeof(SlotTiming));
	s.checksum=slot_checksum(&s);
	FILE* v2=fopen("PPR-SLOT-2.SAV","wb");
	assert(v2 && fwrite(&s,sizeof(s),1,v2)==1 && !fclose(v2));
	pending_slot=-2;
	__real_check_quick_op();
	assert(rem_min==32 && active_mode==MODE_CUSTOM);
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
	menu((int[]){0,DOWN,DOWN,ENTER,0,ENTER,0,ENTER,0,CAPTURE,BACK,BACK,BACK,BACK,-1}, 0);
	assert(manual_slot_read(6,&s) == 1 && s.sequence == 6);
	menu((int[]){0,DOWN,DOWN,ENTER,0,ENTER,0,ENTER,0,ENTER,-1}, 6);
	__real_check_quick_op();
	assert(manual_slot_read(6,&s) == 1 && s.sequence == 7 && !slot_timing(&s).played_ticks);
	menu((int[]){0,DOWN,DOWN,ENTER,0,DOWN,ENTER,0,SDL_SCANCODE_LEFT,ENTER,-1}, -5);
	__real_check_quick_op();
	assert(rem_min == 35 && rem_tick == 240);
	assert(getenv("SDLPOP_SAVE_PATH") && getenv("SAVE_TEST_LEVEL"));
	pending_slot=6;
	__real_check_quick_op();
	assert(manual_slot_read(6,&s)==1 && slot_timing(&s).played_ticks==elapsed+BASE_FPS);
	enable_quicksave_penalty=0;
	test_hold();
	__real_check_quick_op();
	assert(rem_min==old_min);
	pending_slot=6;
	__real_check_quick_op();
	assert(manual_slot_read(6,&s)==1 && slot_timing(&s).played_ticks==elapsed);
	pending_slot=-5;
	__real_check_quick_op();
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
	assert(!stat(path,&st) && st.st_size>sizeof(Exploration)+8+sizeof(uint64_t));
	// Previous map-aware quicksaves ended before the playtime trailer.
	assert(!truncate(path,st.st_size-4-sizeof(uint64_t)));
	rem_min=1;
	need_quick_load=1;
	__real_check_quick_op();
	assert(rem_min==old_min);
	assert(!truncate(path,st.st_size-sizeof(Exploration)-8-sizeof(uint64_t)));
	memset(explored.rooms,MAP_VISITED,sizeof(explored.rooms));
	rem_min=1;
	need_quick_load=1;
	__real_check_quick_op();
	assert(rem_min==old_min && active_mode==MODE_CUSTOM);
	for (int i=0;i<ROOMCOUNT;i++) assert(explored.rooms[i]==(i==Kid.room-1?MAP_VISITED:0));
	// Truncation inside the required payload must leave live progress untouched.
	assert(!stat(path,&st) && !truncate(path,st.st_size-1));
	rem_min=17;
	hitp_curr=1;
	need_quick_load=1;
	__real_check_quick_op();
	assert(rem_min==17 && hitp_curr==1);
	puts("PASS: six slots, timestamps, playtime, thumbnails, overwrite/cancel, load, damaged file, legacy quicksave");
	exit(0);
}
