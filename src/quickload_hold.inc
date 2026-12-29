// SPDX-License-Identifier: GPL-3.0-or-later
// Only user input needs confirmation. The actual restore still happens at
// check_quick_op, outside the event pump and the menu.
enum { HOLD_MS=750, HOLD_PAD=SDL_NUM_SCANCODES, HOLD_SELECT=HOLD_PAD+PAD_INPUTS, HOLD_MOUSE };
static int menu_select_source;
static int hold_source;
static Uint32 held_ms;
static bool hold_cancelled;

static bool still_held(int source) {
	if (source==HOLD_MOUSE) return (SDL_GetMouseState(NULL,NULL)&SDL_BUTTON_LMASK)!=0;
	if (source==HOLD_SELECT)
		return sdl_controller_ && SDL_GameControllerGetButton(sdl_controller_,SDL_CONTROLLER_BUTTON_A);
	if (source>=HOLD_PAD) return (pad_state[source-HOLD_PAD]&KEYSTATE_HELD)!=0;
	return source>0 && (key_states[source]&KEYSTATE_HELD)!=0;
}

// Observe releases before a second press in the same event batch can mask them.
void quickload_pad_released(int index) {
	if (hold_source==HOLD_PAD+index) hold_cancelled=true;
}

void quickload_event(const SDL_Event *e) {
	if (e->type==SDL_WINDOWEVENT && (e->window.event==SDL_WINDOWEVENT_FOCUS_LOST ||
	    e->window.event==SDL_WINDOWEVENT_MINIMIZED)) {
		// The initiating key may still be queued in this same event batch.
		if ((last_key_scancode & ~WITH_SHIFT)==SDL_SCANCODE_F9) last_key_scancode=0;
		hold_cancelled=true;
		return;
	}
	if (!hold_source) return;
	switch (e->type) {
		case SDL_KEYUP:
			if (hold_source==(int)e->key.keysym.scancode) hold_cancelled=true;
			break;
		case SDL_KEYDOWN:
			if (!e->key.repeat) hold_cancelled=true;
			break;
		case SDL_CONTROLLERDEVICEREMOVED:
		case SDL_CONTROLLERBUTTONDOWN:
		case SDL_MOUSEBUTTONDOWN:
			hold_cancelled=true;
			break;
		case SDL_MOUSEBUTTONUP:
			if (hold_source==HOLD_MOUSE) hold_cancelled=true;
			break;
		case SDL_CONTROLLERBUTTONUP:
			if (hold_source==HOLD_SELECT && e->cbutton.button==SDL_CONTROLLER_BUTTON_A)
				hold_cancelled=true;
			break;
	}
}

void draw_quickload_hold(void) {
	if (!hold_source) return;
	if (!is_overlay_displayed) SDL_BlitSurface(onscreen_surface_,NULL,merged_surface,NULL);
	is_overlay_displayed=true;
	const char *key=hold_source==HOLD_MOUSE?"left click":
		hold_source==HOLD_SELECT?pad_label(sdl_controller_,SOUTH):
		hold_source>=HOLD_PAD?pad_label(sdl_controller_,hold_source-HOLD_PAD):
		SDL_GetScancodeName(hold_source);
	char title[96];
	snprintf(title,sizeof(title),"Hold %s to quickload",key);
	SDL_Rect box={140,152,360,96};
	surface_type *target=current_target_surface;
	current_target_surface=overlay_surface;
	paint(140,152,360,96,NAVY);
	paint(140,152,360,2,GOLD);
	caption(320,176,UI_BOLD,IVORY,title,true);
	paint(164,197,312,6,RULE);
	paint(164,197,312*held_ms/HOLD_MS,6,GOLD);
	caption(320,225,UI_SMALL,MUTED,"Release to cancel",true);
	current_target_surface=target;
	SDL_BlitSurface(overlay_surface,&box,merged_surface,&box);
}

static bool confirm_load_input(int source) {
	if (!enable_quicksave || trial_level || recording || replaying || current_dialog_box ||
	    is_ending_sequence || (start_level>=0 && (demo_mode || is_cutscene)) || !still_held(source))
		return false;

	// Like other modal prompts, keep processing SDL events but do not step
	// the simulation. Releasing or losing focus cancels without loading.
	Uint32 start=SDL_GetTicks();
	hold_cancelled=false;
	hold_source=source;
	held_ms=0;
	while (!hold_cancelled && still_held(source)) {
		held_ms=SDL_GetTicks()-start;
		if (held_ms>=HOLD_MS) break;
		update_screen();
		SDL_Delay(10);
		process_events();
	}
	bool confirmed=!hold_cancelled && held_ms>=HOLD_MS;
	hold_source=0;
	clear_kbd_buf();
	clear_menu_controls();
	if (is_menu_shown) need_full_menu_redraw_count=2;
	else update_screen();
	if (confirmed) need_quick_load=1;
	return confirmed;
}

bool confirm_quickload(void) {
	// A mapped controller press injects F9 without setting the keyboard bit.
	if (!is_menu_shown && !(key_states[SDL_SCANCODE_F9]&KEYSTATE_HELD))
		for (int i=0;i<PAD_INPUTS;i++)
			if (pad_map[i]==PAD_LOAD && still_held(HOLD_PAD+i))
				return confirm_load_input(HOLD_PAD+i);
	return confirm_load_input(SDL_SCANCODE_F9);
}
