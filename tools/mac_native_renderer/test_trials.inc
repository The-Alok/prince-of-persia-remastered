// SPDX-License-Identifier: GPL-3.0-or-later
static void test_trial(void) {
	static int phase;
	assert(!is_menu_shown && trial_level==current_level && !enable_quicksave);
	assert(!time_assists_active() && !recording && !replaying);
	if (*input=='{') {
		input=".PDDDE./";
		is_paused=is_menu_shown=1;
		draw_menu();
		abort();
	}
	if (*input=='}') {
		assert(!trial_saved);
		trial_ticks=60;
		trial_complete();
		assert(!trial_saved);
		puts("PASS: malformed trial records remain untouched");
		exit(0);
	}
	if (*input=='<') {
		assert(trial_level==14 && trial_ticks==0);
		next_room=custom->win_room;
		drawn_room=1;
		check_the_end();
		assert(next_level==15);
		puts("PASS: final room finishes the trial before the campaign ending");
		exit(0);
	}
	if (*input=='[') {
		assert(!trial_ticks && trial_level==atoi(getenv("TRIAL_TEST_LEVEL")));
		assert(hitp_curr==3 && Kid.room>0);
		if (trial_level==6) {
			loadkid();
			Char.room=custom->falling_exit_room;
			Char.y=211;
			roomleave_result=leave_room();
			assert(roomleave_result==-2);
			exit_room_timer=1;
			play_frame();
			assert(next_level==7);
			trial_reset();
			assert(roomleave_result==-1 && next_level==6);
			puts("PASS: falling exit cannot finish a fresh retry");
		} else if (trial_level==12) {
			Kid.room=custom->tbl_seamless_exit[12];
			exit_room_timer=1;
			play_frame();
			assert(next_level==13 && seamless);
			trial_reset();
			assert(!seamless && next_level==12);
			puts("PASS: seamless exit and retry");
		}
		exit(0);
	}
	if (phase==0) {
		assert(!trial_ticks && !trial_previous);
		for (int i=1;i<=14;i++) for (int r=0;r<3;r++) {
			Uint32 t=trial_target(i,r);
			assert(trial_medal(i,t)==r && trial_medal(i,t+1)==r+1);
		}
		phase=1;
		return;
	}
	if (phase==1 && trial_ticks>=20) {
		need_quick_save=need_quick_load=pending_slot=1;
		__real_check_quick_op();
		assert(!need_quick_save && !need_quick_load && !pending_slot);
		last_key_scancode=SDL_SCANCODE_L|WITH_SHIFT;process_key();
		assert(next_level==current_level);
		update_screen();capture("trial-clock");
		Uint32 frozen=trial_ticks;
		input=".PB";
		is_menu_shown=is_paused=1;
		draw_menu();menu_was_closed();
		assert(!*input && trial_ticks==frozen);
		input=">";
		checkpoint=1;
		last_key_scancode=SDL_SCANCODE_F4;process_key();
		assert(is_restart_level);
		phase=2;
		return;
	}
	if (phase==2) {
		assert(!trial_ticks && !checkpoint && hitp_curr==3);
		phase=3;
		return;
	}
	if (phase==3 || phase==5) {
		trial_ticks=phase==3?60*60:47*60;
		loadkid();
		seqtbl_offset_char(seq_70_go_up_on_level_door);
		for (int i=0;i<30 && next_level==1;i++) play_seq();
		assert(next_level==2);
		input=phase==3?".F.E":".F.B.O";
		phase++;
		return;
	}
	if (phase==4) {
		assert(!trial_ticks && trial_previous==3605 && trial_best(1)==3605);
		phase=5;
	}
}
