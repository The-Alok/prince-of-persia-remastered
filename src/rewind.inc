// SPDX-License-Identifier: GPL-3.0-or-later
// A tick is one iteration of play_level_2. The normal game clock counts
// 12 ticks per second. Combat and speed settings can change wall time.
enum { REWIND_STEP = 60, REWIND_CAPACITY = 3 * REWIND_STEP };
byte enable_time_assists=1;
static struct {
	byte state[sizeof(slot_data.state)];
	word exit_timer, resurrection;
	short room_result, mirror;
	byte fall;
} history[REWIND_CAPACITY];
static int head, retained;
static bool requested;

bool time_assists_active(void) {
	return !trial_level && enable_time_assists && (active_mode==MODE_REMASTERED || active_mode==MODE_ADVENTURE)
		&& !recording && !replaying && !is_cutscene && !is_ending_sequence && !demo_mode
		&& start_level>=0 && current_level>=1 && current_level<=14 && next_level==current_level
		&& rem_min!=0;
}

const char *continue_prompt(void) {
	if (trial_level && !is_joyst_mode) return "F4 Retry";
	if (!time_assists_active() || is_joyst_mode) return "Press Button to Continue";
	return rewind_available() ? "F4 Retry   F5 Rewind" : "F4 Retry";
}

bool rewind_available(void) {
	return retained && time_assists_active();
}

void rewind_reset(void) {
	head=retained=0;
	requested=false;
}

void rewind_request(void) {
	if (rewind_available()) requested=true;
}

// Use the same field order as saves without writing files or changing their
// format. Only fully serialized snapshots can enter the ring.
static size_t offset;
static int capture_field(void *data,size_t size) {
	if (size>sizeof(history[head].state)-offset) return 0;
	memcpy(history[head].state+offset,data,size);
	offset+=size;
	return 1;
}

static int rewind_field(void *data,size_t size) {
	memcpy(data,history[head].state+offset,size);
	offset+=size;
	return 1;
}

static void restore_history(void) {
	sands_fx_reset();
	stats_interrupt();
	stop_sounds();
	next_sound=-1;
	remove_flash();
	// Clear the full HUD, including any extra health gained after this tick.
	const rect_type hud={192,0,200,320};
	draw_rect(&hud,color_0_black);
	text_time_remaining=text_time_total=0;
	is_show_time=0;
	offset=0;
	quick_process(rewind_field);
	next_room=drawn_room;
	load_room_links();
	if (custom->tbl_level_type[current_level]) gen_palace_wall_colors();
	different_room=need_full_redraw=need_redraw_because_flipped=0;
	redraw_screen(0);
	// Drawing can advance visual RNG and overwrite actor scratch registers.
	offset=0;
	quick_process(rewind_field);
	exit_room_timer=history[head].exit_timer;
	resurrect_time=history[head].resurrection;
	roomleave_result=history[head].room_result;
	jumped_through_mirror=history[head].mirror;
	fall_frame=history[head].fall;
	hitp_delta=guardhp_delta=1;
	draw_hp();
	display_text_bottom("REWIND");
	text_time_remaining=text_time_total=12;
	update_screen();
	reset_timer(timer_1);
}

void rewind_frame(void) {
	if (!time_assists_active()) {
		rewind_reset();
		return;
	}
	if (requested && retained) {
		int steps=MIN(retained,REWIND_STEP);
		head=(head+REWIND_CAPACITY-steps)%REWIND_CAPACITY;
		retained-=steps;
		requested=false;
		restore_history();
	}
	// Freeze history throughout death, even during the continue countdown.
	if (Kid.alive>=0 || !hitp_curr || Kid.room<1 || Kid.room>ROOMCOUNT ||
	    Kid.room!=drawn_room || different_room) return;
	offset=0;
	if (!quick_process(capture_field)) {
		rewind_reset();
		return;
	}
	history[head].exit_timer=exit_room_timer;
	history[head].resurrection=resurrect_time;
	history[head].room_result=roomleave_result;
	history[head].mirror=jumped_through_mirror;
	history[head].fall=fall_frame;
	head=(head+1)%REWIND_CAPACITY;
	if (retained<REWIND_CAPACITY) retained++;
}
