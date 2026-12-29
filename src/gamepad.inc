// SPDX-License-Identifier: GPL-3.0-or-later
#define PAD_DEFAULTS { PAD_UP, PAD_DOWN, PAD_ACTION, PAD_RETRY, PAD_LOAD, PAD_SAVE, PAD_REWIND, PAD_ACTION, PAD_FILTER, PAD_GRAPHICS }
Uint8 pad_map[PAD_INPUTS]=PAD_DEFAULTS;
int pad_state[PAD_INPUTS];
int pad_lost;

void reset_pad_map(void) {
	static const Uint8 defaults[]=PAD_DEFAULTS;
	memcpy(pad_map,defaults,sizeof(pad_map));
	memset(pad_state,0,sizeof(pad_state));
}

// Keep simultaneous sources independent. Releasing X must not release a held trigger.
int pad_pressed(int action,int mask) {
	for(int i=0;i<PAD_INPUTS;i++)
		if(pad_map[i]==action && (pad_state[i]&mask)) return 1;
	return 0;
}

static void clear_pad_state(void) {
	memset(pad_state,0,sizeof(pad_state));
	memset(joy_button_states,0,sizeof(joy_button_states));
	memset(joy_axis,0,sizeof(joy_axis));
	memset(joy_axis_max,0,sizeof(joy_axis_max));
	memset(joy_left_stick_states,0,sizeof(joy_left_stick_states));
	memset(joy_right_stick_states,0,sizeof(joy_right_stick_states));
	if(sdl_haptic) SDL_HapticClose(sdl_haptic);
	sdl_haptic=NULL;
}

static void pad_refresh_menu(void) {
#ifdef USE_MENU
	extern int need_full_menu_redraw_count;
	if(is_menu_shown) need_full_menu_redraw_count=2;
#endif
}

static void activate_pad(SDL_GameController *p) {
	if(p!=sdl_controller_) clear_pad_state();
	if(p!=sdl_controller_ || !is_joyst_mode) pad_refresh_menu();
	sdl_controller_=p;
	using_sdl_joystick_interface=0;
	is_joyst_mode=1;
	is_keyboard_mode=0;
}

static bool pad_playing(void) {
	return start_level>=0 && current_level>=1 && current_level<=15 &&
		!is_cutscene && !is_ending_sequence && !is_menu_shown && !is_paused && !demo_mode;
}

static void pad_removed(void) {
	if(is_joyst_mode && pad_playing() && !replaying) pad_lost=1;
	clear_pad_state();
	sdl_controller_=NULL;
	using_sdl_joystick_interface=0;
	is_joyst_mode=0;
	is_keyboard_mode=1;
	pad_refresh_menu();
}

static void pad_binding(int index,bool down) {
	if(!down) {
#ifdef USE_MENU
		quickload_pad_released(index);
#endif
		pad_state[index]&=~KEYSTATE_HELD;
		return;
	}
#ifdef USE_MENU
	if ((index==LB || index==RB) && controls_open()) {
		last_key_scancode=SDL_SCANCODE_TAB;
		return;
	}
#endif
	if(is_menu_shown || is_paused) return;
	pad_state[index]|=KEYSTATE_HELD|KEYSTATE_HELD_NEW;
	if(!pad_playing()) {
		if(start_level<0 || is_cutscene) last_key_scancode=SDL_SCANCODE_RETURN;
		return;
	}
	switch(pad_map[index]) {
		case PAD_REWIND: last_key_scancode=SDL_SCANCODE_F5; break;
		case PAD_RETRY: last_key_scancode=SDL_SCANCODE_F4; break;
		case PAD_PAUSE: last_key_scancode=SDL_SCANCODE_BACKSPACE; break;
		case PAD_SAVE: case PAD_LOAD:
			if(enable_quicksave && !recording && !replaying)
				last_key_scancode=pad_map[index]==PAD_SAVE ? SDL_SCANCODE_F6 : SDL_SCANCODE_F9;
			break;
		case PAD_GRAPHICS: queue_graphics_pack_cycle(); break;
		case PAD_FILTER: cycle_video_filter(); break;
		default: break;
	}
}

static void pad_button(SDL_ControllerButtonEvent e) {
	SDL_GameController *p=SDL_GameControllerFromInstanceID(e.which);
	bool down=e.type==SDL_CONTROLLERBUTTONDOWN;
	if(!p || (!down && p!=sdl_controller_)) return;
	if(down) activate_pad(p);
	int raw=-1, binding=-1;
	switch(e.button) {
		case SDL_CONTROLLER_BUTTON_DPAD_LEFT: raw=JOYINPUT_DPAD_LEFT; break;
		case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: raw=JOYINPUT_DPAD_RIGHT; break;
		case SDL_CONTROLLER_BUTTON_DPAD_UP: raw=JOYINPUT_DPAD_UP; break;
		case SDL_CONTROLLER_BUTTON_DPAD_DOWN: raw=JOYINPUT_DPAD_DOWN; break;
		case SDL_CONTROLLER_BUTTON_A: raw=JOYINPUT_A; binding=SOUTH; break;
		case SDL_CONTROLLER_BUTTON_B: raw=JOYINPUT_B; binding=EAST; break;
		case SDL_CONTROLLER_BUTTON_X: raw=JOYINPUT_X; binding=WEST; break;
		case SDL_CONTROLLER_BUTTON_Y: raw=JOYINPUT_Y; binding=NORTH; break;
		case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: binding=LB; break;
		case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: binding=RB; break;
		case SDL_CONTROLLER_BUTTON_LEFTSTICK: binding=LS; break;
		case SDL_CONTROLLER_BUTTON_RIGHTSTICK: binding=RS; break;
		case SDL_CONTROLLER_BUTTON_START:
		case SDL_CONTROLLER_BUTTON_BACK:
			raw=e.button==SDL_CONTROLLER_BUTTON_START ? JOYINPUT_START : JOYINPUT_BACK;
			if(down) last_key_scancode=SDL_SCANCODE_BACKSPACE;
			break;
		default: break;
	}
	if(raw>=0) {
		if(down) joy_button_states[raw]|=KEYSTATE_HELD|KEYSTATE_HELD_NEW;
		else joy_button_states[raw]&=~KEYSTATE_HELD;
	}
	if(binding>=0) pad_binding(binding,down);
}

static void pad_axis(SDL_ControllerAxisEvent e) {
	if(e.axis>=JOY_AXIS_NUM) return;
	SDL_GameController *p=SDL_GameControllerFromInstanceID(e.which);
	if(!p) return;
	bool trigger=e.axis==SDL_CONTROLLER_AXIS_TRIGGERLEFT || e.axis==SDL_CONTROLLER_AXIS_TRIGGERRIGHT;
	if(trigger ? e.value>8000 : abs(e.value)>=MAX(1,joystick_threshold)) activate_pad(p);
	if(p!=sdl_controller_) return;
	int old=joy_axis[e.axis];
	joy_axis[e.axis]=e.value;
	if(abs(e.value)>abs(joy_axis_max[e.axis])) joy_axis_max[e.axis]=e.value;
	if(trigger && (old>8000)!=(e.value>8000))
		pad_binding(e.axis==SDL_CONTROLLER_AXIS_TRIGGERLEFT?LT:RT,e.value>8000);
}
