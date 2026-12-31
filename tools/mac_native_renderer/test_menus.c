// SPDX-License-Identifier: GPL-3.0-or-later
#include "common.h"
#include "pak.h"
#include "gamepad.h"
#include "rewind.h"
#include "exploration.h"
#include "statistics.h"
#include "trials.h"
#include "save_slots.h"
#include <assert.h>

extern int drawn_menu;
int __real_key_test_quit(void);
void __real_check_quick_op(void);
static const char *input;
static int pack;
static void assert_defaults(void) {
	assert(ambience_volume==2 && enable_time_assists);
	assert(enable_flash && enable_fade && warm_torchlight && dust_and_embers && drips_and_sunbeams);
	assert(!ambient_lighting && !dynamic_character_shadows);
	assert(key_up==SDL_SCANCODE_W && key_down==SDL_SCANCODE_S && key_left==SDL_SCANCODE_A &&
	       key_right==SDL_SCANCODE_D && key_jump_left==SDL_SCANCODE_Q && key_jump_right==SDL_SCANCODE_E);
	assert(pad_map[SOUTH]==PAD_UP && pad_map[EAST]==PAD_DOWN && pad_map[WEST]==PAD_ACTION &&
	       pad_map[NORTH]==PAD_RETRY && pad_map[LT]==PAD_REWIND && pad_map[RT]==PAD_ACTION &&
	       pad_map[LB]==PAD_LOAD && pad_map[RB]==PAD_SAVE && pad_map[LS]==PAD_FILTER && pad_map[RS]==PAD_GRAPHICS);
}
static Uint32 preview_sum(void) {
	SDL_Surface *frame=get_final_surface();
	assert(frame->format->format==SDL_PIXELFORMAT_RGB24);
	Uint32 total=0;
	for (int y=66;y<258;y++) {
		byte *p=(byte*)frame->pixels+y*frame->pitch+304*3;
		for (int x=0;x<320*3;x++) total+=p[x];
	}
	return total;
}
// The animated preview advances independently. Check the underlying
// floor strip so flicker and sparks cannot obscure the small contact.
static Uint32 contact_sum(void) {
	Uint32 total = 0;
	for (int y = 224; y < 246; ++y) {
		byte *pixels = (byte *)onscreen_surface_->pixels + y * onscreen_surface_->pitch;
		for (int x = 0; x < 160 * 3; ++x) total += pixels[x];
	}
	return total;
}
static void capture(const char *name) {
	char path[1024];
	snprintf(path,sizeof(path),"%s/%s.png",getenv("MENU_OUTPUT"),name);
	assert(!IMG_SavePNG(get_final_surface(),path));
}

void __real_SDL_RenderPresent(SDL_Renderer*);
void __wrap_SDL_RenderPresent(SDL_Renderer* r) {
	__real_SDL_RenderPresent(r);
	static int frames;
	if (input && *input=='I' && !is_menu_shown && start_level<0 && ++frames==20) {
		capture("intro");
		puts("PASS: original intro renders");exit(0);
	}
}

int __wrap_key_test_quit(void) {
	if (!is_menu_shown || last_key_scancode) return __real_key_test_quit();
	if (!input) {
		pack=graphics_pack_index;
		input=getenv("MENU_INPUT");
	}
	static Uint32 lit,original;
	char c=*input++;
	switch(c) {
		case '(':assert(!drawn_menu);capture("pause-mac");return 0;
		case ')':assert(drawn_menu==1);capture("settings-mac");return 0;
		case '{':assert(drawn_menu==1);capture("visuals-mac");original=preview_sum();return 0;
		case '}':assert(graphics_pack_index!=pack && preview_sum()!=original);capture("visuals-alt");return 0;
		case ',':assert(warm_torchlight && !dynamic_character_shadows);original=contact_sum();capture("shadows-off");return 0;
		case ';':assert(warm_torchlight && !dynamic_character_shadows && contact_sum()==original);return 0;
		case '~':capture("shadows-on");assert(warm_torchlight && dynamic_character_shadows && contact_sum()<original);return 0;
		case '[':assert(warm_torchlight);lit=preview_sum();capture("warm-on");return 0;
		case ']':assert(!warm_torchlight && lit>preview_sum()+10000);capture("warm-off");return 0;
		case '_':assert(drawn_menu==0);capture("save-options");return 0;
		case '6':
			assert(drawn_menu==1);
			puts("PASS: damaged slots leave Settings directly after New game");
			exit(0);
		case '8':assert(drawn_menu==1);capture("keyboard");return 0;
		case '9':assert(drawn_menu==1);capture("live-settings");return 0;
		case 'F':assert(drawn_menu==10);capture(trial_previous?"trial-improved":"trial-first");return 0;
		case 'I':assert(drawn_menu==9);capture("trial-select");return 0;
		case 'O':
			assert(drawn_menu==9 && !trial_level && trial_best(1)==2825);
			capture("trial-best");
			puts("PASS: trial records, medal boundaries, pause, F4, results, retry and return");
			exit(0);
		case '.':return 0;
		case 'J':key_up=SDL_SCANCODE_RETURN;is_joyst_mode=1;joy_button_states[JOYINPUT_A]=0;return 0;
		case 'K':joy_button_states[JOYINPUT_A]=KEYSTATE_HELD;return 0;
		case 'D':return SDL_SCANCODE_DOWN;
		case 'U':return SDL_SCANCODE_UP;
		case 'L':return SDL_SCANCODE_LEFT;
		case 'R':return SDL_SCANCODE_RIGHT;
		case 'E':return SDL_SCANCODE_RETURN;
		case 'B':return SDL_SCANCODE_ESCAPE;
		case '%':assert(controls_open());return SDL_SCANCODE_TAB;
		case 'W': {
			assert(controls_open());
			capture("gamepad-offline");
			int device=SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER,SDL_CONTROLLER_AXIS_MAX,SDL_CONTROLLER_BUTTON_MAX,0);
			assert(device>=0);
			process_events();
			assert(is_joyst_mode && sdl_controller_);
			return 0;
		}
		case 'Q':
			capture("gamepad");
			assert(!SDL_JoystickDetachVirtual(SDL_NumJoysticks()-1));
			process_events();
			assert(!pad_lost);
			return 0;
		case 'V':assert(drawn_menu==4);capture("presets");return 0;
		case 'M':assert(!drawn_menu);capture("main");return 0;
		case 'H':assert(!drawn_menu && start_level<0);capture("continue");return 0;
		case 'y':assert(drawn_menu==8);capture("badge-progress");return 0;
		case 'X':assert(drawn_menu==8);capture("badge-secret");return 0;
		case 'k':
			assert(drawn_menu==8 && achievement_notice()<0);
			for (int i=0;i<BADGE_COUNT;i++) assert(badge_progress[i]==achievements[i].goal);
			capture("badges");
			puts("PASS: all badges restored from lifetime totals");exit(0);
		case 'u':assert(!achievement_alerts);capture("alert-settings");return 0;
		case 'i':assert(drawn_menu==8);capture("statistics");return 0;
		case 'j':assert(drawn_menu==8);capture("records");return 0;
		case 'l': {
			assert(drawn_menu==8);
			const PlayerStats *s=stats_read();
			assert(s->best[0]==3666 && s->clears==3 && s->deaths==1 && s->enemies==1 && s->potions==1);
			assert(s->rooms[0]==3 && s->ticks==3688);
			puts("PASS: statistics persist across processes");
			exit(0);
		}
		case 'r':assert(drawn_menu==7);capture("map-controller");return 0;
		case 'x':assert(ambience_volume==2);capture("audio-settings");return 0;
		case 'z':assert(drips_and_sunbeams);capture("weather-settings");return 0;
		case 'w':assert(dust_and_embers && ambient_lighting && warm_torchlight);capture("particle-settings");return 0;
		case 'v':assert(ambient_lighting && warm_torchlight && !dynamic_character_shadows);capture("ambient-settings");return 0;
		case 't':assert(!ambient_lighting && warm_torchlight && !dynamic_character_shadows);capture("warm-settings");return 0;
		case 'm':assert(drawn_menu==7);capture("map-overview");return 0;
		case 'n':assert(drawn_menu==7);capture("map-nearby");return 0;
		case 'o':assert(drawn_menu==7);capture("map-start");return 0;
		case 'p':assert(drawn_menu==7);capture("map-hidden");return 0;
		case 'q':return SDL_SCANCODE_M;
		case 'a':assert(drawn_menu==6);capture("guide-movement");return 0;
		case 'b':assert(drawn_menu==6);capture("guide-ledges");return 0;
		case 'c':assert(drawn_menu==6);capture("guide-combat");return 0;
		case 'd':assert(drawn_menu==6);capture("guide-drawn");return 0;
		case 'e':assert(drawn_menu==6);capture("guide-hanging");return 0;
		case 'f':
			assert(drawn_menu==6);
			capture("guide-pad");
			memset(pad_map,PAD_NONE,sizeof(pad_map));
			return 0;
		case 'g':assert(drawn_menu==6);capture("guide-unassigned");return 0;
		case 'h':assert(!drawn_menu);capture("guide-return");return 0;
		case 'N':capture("assists");return 0;
		case 'Y':assert(!drawn_menu);capture("rewind-pause");return 0;
		case 'P':assert(!drawn_menu);capture(trial_level?"trial-pause":"pause");return 0;
		case 'S':assert(drawn_menu==1);capture("settings");return 0;
		case 'C':assert(drawn_menu==3);capture("credits");return 0;
		case 'Z':assert(drawn_menu==2);capture("autosave");return 0;
		case '/':
			assert(drawn_menu==9 && !trial_level && active_mode==MODE_CUSTOM && enable_quicksave);
			puts("PASS: pause to trial selector restores campaign settings");
			exit(0);
		case 'A':assert(drawn_menu==2);capture("load");return 0;
		case 'G':assert(graphics_pack_index!=pack);return 0;
		case 'T':capture("confirm");return 0;
		default: fprintf(stderr,"Unexpected input %d menu %d\n",c,drawn_menu); abort();
	}
}

#include "test_trials.inc"

void __wrap_check_quick_op(void) {
	if (trial_level) { test_trial(); return; }
	assert(input && current_level==1 && !is_menu_shown);
	if (*input=='*') {
		static int frames;
		__real_check_quick_op();
		if (++frames<12) return;
		assert_defaults();
		assert(!strcmp(graphics_pack_name,"mac_native_full") && rewind_available());
		char_type kid=Kid,guard=Guard;
		dword seed=random_seed;
		int tick=rem_tick,minutes=rem_min,crossing=exit_room_timer;
		input=".(DE.)DDE.{R.}LDDDDDDDD.[L.]RDDDD.,R.~L.;BBDE._B.B";
		is_paused=is_menu_shown=1;
		draw_menu();
		menu_was_closed();
		assert(!*input && graphics_pack_index==pack);
		assert(seed==random_seed && tick==rem_tick && minutes==rem_min && crossing==exit_room_timer);
		assert(!memcmp(&kid,&Kid,sizeof(Kid)) && !memcmp(&guard,&Guard,sizeof(Guard)));
		assert_defaults();
		puts("PASS: live pause, graphics pack, glow and shadow toggles preserve actors, RNG and timers");
		exit(0);
	}
	if (*input=='$' || *input==';') {
		static int pass;
		if (!pass++) return;
		if (*input==';') {
			achievement_alerts=1;
			load_ingame_settings();
			assert(!achievement_alerts);
			stats_potion(); stats_tick(5);
			assert(badge_progress[0]==1 && achievement_notice()<0);
			puts("PASS: silent achievements and alert preference");
			exit(0);
		}
		assert(achievement_alerts && achievement_notice()<0);
		const int bytes=onscreen_surface_->pitch*400;
		byte *original=malloc(bytes);
		assert(original);
		memcpy(original,onscreen_surface_->pixels,bytes);
		stats_potion(); stats_tick(5);
		assert(achievement_notice()==0);
		surface_type *target=current_target_surface;
		update_screen(); capture("badge-notice");
		assert(current_target_surface==target);
		warm_torchlight=ambient_lighting=dust_and_embers=drips_and_sunbeams=1;
		update_screen(); capture("badge-lighting");
		warm_torchlight=ambient_lighting=dust_and_embers=drips_and_sunbeams=0;
		assert(get_final_surface()==merged_surface);
		assert(memcmp(original,merged_surface->pixels,bytes));
		assert(!memcmp(original,onscreen_surface_->pixels,bytes));
		int offset=384*merged_surface->pitch;
		assert(!memcmp(original+offset,(byte*)merged_surface->pixels+offset,bytes-offset));
		free(original);
		is_paused=1; stats_tick(150); assert(achievement_notice()<0); is_paused=0;
		assert(achievement_notice()==0);
		Guard.charid=charid_2_guard; Guard.alive=-1;
		stats_enemy(); stats_potion(); stats_tick(150);
		assert(achievement_notice()==1);
		stats_tick(150); assert(achievement_notice()<0);
		input=".UUE.DE.L.RRRR.yDR.XB.B.B";
		is_menu_shown=is_paused=1;
		draw_menu(); menu_was_closed();
		assert(!*input);
		assert(badge_progress[FIRST_SECRET]==1 && !badge_progress[10] && !badge_progress[11]);
		for (int i=0;i<10;i++) {stats_enemy();stats_potion();}
		for (int i=0;i<20;i++) {
			current_level=next_level=1+i%14;
			stats_begin(false);
			for (int r=1;r<=12;r++) { Kid.room=r; stats_visit(); }
			if (i==0) {
				assert(badge_progress[9]==12);
				stats_tick(90*BASE_FPS); stats_finish();
				assert(!badge_progress[10]);
			} else {
				stats_tick(5); stats_finish();
				assert(badge_progress[10]);
			}
			assert(badge_progress[11]==MIN(i+1,14));
		}
		for (int i=0;i<BADGE_COUNT;i++) assert(badge_progress[i]==achievements[i].goal);
		puts("PASS: badges, queued notices, pause, HUD, hidden challenges and gallery navigation");
		exit(0);
	}
	if (*input=='=' || *input==':') {
		static int pass;
		if (!pass++) return; // Wait for the real level entry.
		const PlayerStats *s=stats_read();
		if (*input==':') {
			stats_tick(5);
			assert(!stats_flush());
			puts("PASS: damaged statistics protected");
			exit(0);
		}
		assert(!s->ticks && s->rooms[0]==1);
		Kid.room=2; stats_visit(); stats_visit(); Kid.room=1;
		assert(s->rooms[0]==3);
		stats_tick(5); stats_tick(6);
		assert(s->ticks==11);
		curr_tilepos=1;
		do_pickup(0);
		do_pickup(-1);
		Guard.charid=charid_2_guard; Guard.alive=-1;
		on_guard_killed();
		Guard.charid=charid_1_shadow; on_guard_killed();
		hitp_curr=1; hitp_delta=-1; guardhp_delta=0;
		do_delta_hp(); do_delta_hp();
		assert(s->deaths==1 && s->potions==1 && s->enemies==1);
		hitp_curr=3;
		replaying=1; stats_tick(5); stats_potion(); stats_finish(); replaying=0;
		recording=1; stats_tick(5); stats_enemy(); recording=0;
		assert(s->ticks==11 && s->potions==1 && !s->clears);
		stats_begin(false);
		for (int i=0;i<609;i++) stats_tick(6);
		stats_tick(12);
		loadkid();
		seqtbl_offset_char(seq_70_go_up_on_level_door);
		for (int i=0;i<30 && next_level==1;i++) play_seq();
		assert(next_level==2);
		stats_finish(); // Duplicate callbacks must not count twice.
		next_level=1;
		assert(s->best[0]==3666 && s->clears==1);
		stats_begin(true); stats_tick(5); stats_finish();
		stats_begin(false); stats_tick(6); stats_interrupt(); stats_finish();
		assert(s->best[0]==3666 && s->clears==3 && s->ticks==3688);
		input=".UUE.DE.iR.jB.B.B";
		is_menu_shown=is_paused=is_joyst_mode=1;
		draw_menu(); menu_was_closed();
		assert(!*input && s->ticks==3688);
		puts("PASS: totals, unique rooms, deaths, potions, guard, replay exclusions and level times");
		exit(0);
	}
	if (*input=='+') {
		assert(ambience_volume==2);
		ambience_volume=0;
		load_ingame_settings();
		assert(ambience_volume==2);
		puts("PASS: environmental audio volume persists");
		exit(0);
	}
	if (*input=='&') {
		assert(drips_and_sunbeams && dust_and_embers && ambient_lighting && warm_torchlight && dynamic_character_shadows);
		dynamic_character_shadows=drips_and_sunbeams=dust_and_embers=ambient_lighting=warm_torchlight=0;
		load_ingame_settings();
		assert(drips_and_sunbeams && dust_and_embers && ambient_lighting && warm_torchlight && dynamic_character_shadows);
		update_screen();
		assert(get_final_surface()==merged_surface);
		puts("PASS: particle and lighting settings persist independently of character shadows");
		exit(0);
	}
	if (*input=='#') {
		static int pass;
		__real_check_quick_op();
		if (!pass++) return;
		assert(map_available() && Kid.room==1 && explored.rooms[0]==MAP_VISITED);
		for (int i=1;i<ROOMCOUNT;i++) assert(!explored.rooms[i]);
		input=".oq";
		last_key_scancode=SDL_SCANCODE_M;
		do_paused();
		assert(!*input && !is_paused);
		// Changing every tile outside the first room must leave the map identical.
		level_type original=level;
		memset(level.fg+30,tiles_20_wall,sizeof(level.fg)-30);
		drawn_room=2;
		map_visit(Kid.room);
		input=".pq";
		last_key_scancode=SDL_SCANCODE_M;
		do_paused();
		level=original;
		drawn_room=1;
		char_type actor=Kid;
		const int route[]={2,3,9,3,2,6,8,11,14,7,20,12,15,10,19,4,14,11,8,6,2,1};
		for (int i=0;i<COUNT(route);i++) {
			int from=Kid.room;
			Kid.room=route[i];
			map_visit(from);
			assert(explored.rooms[Kid.room-1]&MAP_VISITED);
		}
		assert((explored.rooms[0]&8) && !explored.rooms[4]);
		Exploration expected=explored;
		int clock=rem_tick;
		dword seed=random_seed;
		input=".mE.nB.B";
		last_key_scancode=SDL_SCANCODE_M;
		do_paused();
		assert(!*input && !is_paused && rem_tick==clock && seed==random_seed);
		assert(!memcmp(&actor,&Kid,sizeof(Kid)) && !memcmp(&original,&level,sizeof(level)));
		is_joyst_mode=1;
		input=".UUUE.rB.B";
		is_menu_shown=is_paused=1;
		draw_menu();
		menu_was_closed();
		assert(!*input);
		is_joyst_mode=0;
		stats_tick(5);
		pending_slot=1;need_quick_save=1;
		__real_check_quick_op();
		map_reset();
		stats_tick(6);
		pending_slot=-1;
		__real_check_quick_op();
		assert(!memcmp(&expected,&explored,sizeof(expected)));
		map_reset();
		need_quick_load=1;
		__real_check_quick_op();
		assert(!memcmp(&expected,&explored,sizeof(expected)));
		pending_slot=-AUTO_SLOT;
		__real_check_quick_op();
		assert(explored.rooms[0]==MAP_VISITED && !explored.rooms[1]);
		stats_finish();
		const PlayerStats *s=stats_read();
		assert(s->ticks==11 && s->clears==1 && !s->best[0]);
		recording=1;assert(!map_available());recording=0;
		replaying=1;assert(!map_available());replaying=0;
		puts("PASS: map visits, traversed links, paused state, manual/quick/autosave isolation");
		exit(0);
	}
	if (*input=='?') {
		__real_check_quick_op();
		int clock=rem_tick;
		dword seed=random_seed;
		Kid.sword=sword_2_drawn;
		key_action=SDL_SCANCODE_F1;
		last_key_scancode=SDL_SCANCODE_F1;
		process_key();
		assert(!is_paused);
		key_action=SDL_SCANCODE_Z;
		char_type original=Kid;
		input=".dB.B";
		last_key_scancode=SDL_SCANCODE_F1;
		do_paused();
		assert(!*input && !is_paused && !memcmp(&Kid,&original,sizeof(Kid)));
		Kid.sword=sword_0_sheathed;
		Kid.action=actions_6_hang_straight;
		is_joyst_mode=1;
		pad_map[SOUTH]=PAD_ACTION;
		input=".eR.fR.gB.hB";
		last_key_scancode=SDL_SCANCODE_F1;
		do_paused();
		assert(!*input && !is_paused && rem_tick==clock && seed==random_seed);
		puts("PASS: guide pages, F1, keyboard and controller labels, frozen game state");
		exit(0);
	}
	if (*input=='^') {
		static int tick=-1;
		static Uint32 before_rewind;
		static char_type original;
		static int clock;
		static dword seed;
		if (tick<0) assert(enable_time_assists);
		__real_check_quick_op();
		++tick;
		if (tick==7) {
			original=Kid;clock=rem_tick;seed=random_seed;
		}
		if (tick==65) {
			before_rewind=stats_read()->ticks;
			assert(before_rewind>=60*5);
			// Additional discovery made after the target tick survives rewind.
			int room=Kid.room;
			Kid.room=5;map_visit(0);Kid.room=room;
			last_key_scancode=SDL_SCANCODE_F5;
		}
		if (tick==67) {
			assert(rem_tick==clock && random_seed==seed && !memcmp(&original,&Kid,sizeof(Kid)));
			assert(explored.rooms[4]&MAP_VISITED);
			stats_finish();
			const PlayerStats *s=stats_read();
			assert(s->ticks>before_rewind && !s->best[0] && s->clears==1);
			puts("PASS: level loop reproduces actor, clock and RNG after 60-tick rewind");
			Kid.alive=1;hitp_curr=0;
			last_key_scancode=SDL_SCANCODE_F4;
		}
		if (tick==69) {
			assert(!rewind_available() && Kid.alive<0 && hitp_curr>0);
			assert(explored.rooms[4]&MAP_VISITED);
			puts("PASS: immediate level retry clears rewind history");
			exit(0);
		}
		return;
	}
	if (*input=='|') {
		assert_defaults();
		puts("PASS: Restore defaults reapplies all presentation and input defaults");
		exit(0);
	}
	if (*input=='~') {
		static int pass;
		__real_check_quick_op();
		if (!pass++) return;
		assert(active_mode==MODE_REMASTERED && enable_time_assists && time_assists_active());
		assert_defaults();
		save_ingame_settings();
		enable_time_assists=0;
		load_ingame_settings();
		assert(enable_time_assists && !rewind_available());
		SaveSlot before,after;
		assert(manual_slot_read(AUTO_SLOT,&before)==1);
		assert(before.version==3 && slot_timing(&before).saved_at && !slot_timing(&before).played_ticks);
		int hp=hitp_curr,room=Kid.room;
		for (int i=0;i<200;i++) {
			rem_tick=700-i;
			random_seed=4000+i;
			exit_room_timer=i%3;
			rewind_frame();
		}
		assert(rewind_available());
		// Death and the continue countdown must not consume history.
		Kid.alive=1;
		hitp_curr=0;
		text_time_total=text_time_remaining=288;
		for (int i=0;i<225;i++) rewind_frame();
		last_key_scancode=SDL_SCANCODE_F5;
		process_key();
		rewind_frame();
		assert(rem_tick==560 && random_seed==4140 && exit_room_timer==2);
		assert(Kid.alive<0 && hitp_curr==hp && Kid.room==room && text_time_total!=288);
		capture("rewound");
		// The pause command must branch from the restored past.
		input=".YDDDE";
		is_menu_shown=is_paused=1;
		draw_menu();
		menu_was_closed();
		assert(!*input);
		rewind_frame();
		assert(rem_tick==619 && random_seed==4081);
		rewind_request();rewind_frame();
		rewind_request();rewind_frame();
		assert(random_seed==4020);
		assert(manual_slot_read(AUTO_SLOT,&after)==1 && !memcmp(&before,&after,sizeof(before)));
		pending_slot=-AUTO_SLOT;
		__real_check_quick_op();
		assert(!rewind_available());
		rewind_frame();
		assert(rewind_available());
		recording=1;rewind_frame();recording=0;
		assert(!rewind_available());
		replaying=1;rewind_frame();replaying=0;
		assert(!rewind_available());
		for (int mode=0;mode<MODE_COUNT;mode++) {
			select_mode(mode);
			assert(time_assists_active()==(mode==MODE_REMASTERED || mode==MODE_ADVENTURE));
		}
		select_mode(MODE_ADVENTURE);
		last_key_scancode=SDL_SCANCODE_F4;process_key();
		assert(!is_restart_level);
		Kid.alive=1;hitp_curr=0;
		last_key_scancode=SDL_SCANCODE_F4;process_key();
		assert(is_restart_level);
		puts("PASS: assist settings, rewind history, death, branching, autosave, replay exclusions and instant retry");
		exit(0);
	}
	if (*input=='%') {
		assert(pad_map[SOUTH]==PAD_DOWN);
		save_ingame_settings();
		reset_pad_map();
		load_ingame_settings();
		assert(pad_map[SOUTH]==PAD_DOWN);
		int idx=SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER,SDL_CONTROLLER_AXIS_MAX,SDL_CONTROLLER_BUTTON_MAX,0);
		assert(idx>=0);
		SDL_Joystick *joy=SDL_JoystickOpen(idx);
		assert(joy);
		process_events();
		const int buttons[]={SDL_CONTROLLER_BUTTON_LEFTSHOULDER,SDL_CONTROLLER_BUTTON_RIGHTSHOULDER,
		                     SDL_CONTROLLER_BUTTON_Y};
		const int codes[]={SDL_SCANCODE_F9,SDL_SCANCODE_F6,SDL_SCANCODE_F4};
		for (int i=0;i<COUNT(buttons);i++) {
			assert(!SDL_JoystickSetVirtualButton(joy,buttons[i],1));
			process_events();
			assert(read_key()==codes[i]);
			assert(!SDL_JoystickSetVirtualButton(joy,buttons[i],0));
			process_events();
		}
		assert(!SDL_JoystickSetVirtualAxis(joy,SDL_CONTROLLER_AXIS_TRIGGERLEFT,32767));
		process_events();
		assert(read_key()==SDL_SCANCODE_F5);
		assert(!SDL_JoystickSetVirtualAxis(joy,SDL_CONTROLLER_AXIS_TRIGGERLEFT,-32768));
		process_events();
		SDL_Event key={.type=SDL_KEYDOWN};
		key.key.keysym.scancode=SDL_SCANCODE_W;
		assert(SDL_PushEvent(&key)==1);
		process_events();
		assert(is_keyboard_mode && !is_joyst_mode);
		read_keyb_control();
		assert(control_y==CONTROL_HELD_UP);
		key.type=SDL_KEYUP;
		assert(SDL_PushEvent(&key)==1);
		process_events();
		clear_kbd_buf();
		assert(!SDL_JoystickSetVirtualButton(joy,SDL_CONTROLLER_BUTTON_A,1));
		assert(!SDL_JoystickSetVirtualButton(joy,SDL_CONTROLLER_BUTTON_X,1));
		assert(!SDL_JoystickSetVirtualAxis(joy,SDL_CONTROLLER_AXIS_TRIGGERRIGHT,32767));
		process_events();
		assert(is_joyst_mode && pad_pressed(PAD_DOWN,KEYSTATE_HELD));
		assert(pad_state[WEST] && pad_state[RT]);
		assert(!SDL_JoystickSetVirtualButton(joy,SDL_CONTROLLER_BUTTON_X,0));
		process_events();
		assert(!(pad_state[WEST]&KEYSTATE_HELD) && pad_pressed(PAD_ACTION,KEYSTATE_HELD));
		int idle=SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER,SDL_CONTROLLER_AXIS_MAX,SDL_CONTROLLER_BUTTON_MAX,0);
		process_events();
		assert(idle>=0 && !SDL_JoystickDetachVirtual(idle));
		process_events();
		assert(!pad_lost && is_joyst_mode);
		assert(!SDL_JoystickDetachVirtual(idx));
		process_events();
		SDL_JoystickClose(joy);
		assert(pad_lost && !is_joyst_mode && !pad_pressed(PAD_ACTION,KEYSTATE_HELD));
		input="..PB";
		do_paused();
		assert(!pad_lost && !*input && !is_paused);
		puts("PASS: remapping, persistence, simultaneous actions and disconnect pause");
		exit(0);
	}
	if (*input=='@') {
		static int step;
		SaveSlot entry;
		assert(manual_slot_read(AUTO_SLOT,&entry)==1 && entry.sequence==1);
		if (step==0) assert(pending_slot==-AUTO_SLOT);
		__real_check_quick_op();
		assert(active_mode==MODE_ADVENTURE);
		if (++step==2) is_restart_level=1;
		if (step==4) { puts("PASS: autosave loaded, unchanged after restart");exit(0); }
		return;
	}
	if (*input>='0' && *input<='4') {
		static int pass;
		const int minutes[]={37,60,60,-1,45};
		int m=*input-'0';
		assert(active_mode==m && rem_min==minutes[m]);
		if (!pass++) { __real_check_quick_op(); return; }
		if (m==MODE_ADVENTURE) {
			rem_tick=1;show_time();assert(rem_min==-2 && rem_tick==719);
			rem_min=-1;
		}
		SaveSlot slot;
		bool autosave = m==MODE_REMASTERED || m==MODE_ADVENTURE;
		assert(enable_quicksave == (autosave || m==MODE_CUSTOM));
		assert((manual_slot_read(AUTO_SLOT,&slot)==1)==autosave);
		if (autosave) {
			assert(slot.mode==m && slot.level_no==1);
			assert(!fixes->enable_jump_grab && fixes->fix_move_after_drink);
			assert(enable_quicksave_penalty==(m==MODE_REMASTERED));
			pending_slot=1;__real_check_quick_op();
			assert(manual_slot_read(1,&slot)==1 && slot.mode==m);
			need_quick_save=1;__real_check_quick_op();
			select_mode(MODE_CUSTOM);
			need_quick_load=1;__real_check_quick_op();
			assert(active_mode==m);
			select_mode(MODE_CUSTOM);
			pending_slot=-AUTO_SLOT;__real_check_quick_op();
			assert(active_mode==m && rem_min==minutes[m]);
		} else if (m!=MODE_CUSTOM) {
			need_quick_save=1;pending_slot=1;__real_check_quick_op();
			char path[POP_MAX_PATH];
			assert(!need_quick_save && !pending_slot && !file_exists(get_writable_file_path(path,sizeof(path),"QUICKSAVE.SAV")));
			assert(manual_slot_read(1,&slot)==0);
		}
		save_ingame_settings();
		select_mode(MODE_CUSTOM);
		assert(custom->start_minutes_left==37);
		load_ingame_settings();
		assert(custom_saved.start_minutes_left==37 && enable_quicksave && enable_quicksave_penalty);
		printf("PASS: %s rules and Custom restoration\n", mode_names[m]);exit(0);
	}
	if (*input=='!') {
		assert(pending_slot==-1);
		__real_check_quick_op();
		assert(rem_min==28 && active_mode==MODE_REMASTERED);
		puts("PASS: menu restore");exit(0);
	}
	redraw_screen(0);copy_screen_rect(&rect_top);
	rem_min=28;pending_slot=1;__real_check_quick_op();
	display_text_bottom("GAME PAUSED");
	is_paused=is_menu_shown=1;
	draw_menu();
	menu_was_closed();
	assert(!is_restart_level && !pending_slot && !*input);
	puts("PASS: new game, settings, credits, pause and cancel");
	exit(0);
}
