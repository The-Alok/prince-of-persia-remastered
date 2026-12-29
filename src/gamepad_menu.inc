// SPDX-License-Identifier: GPL-3.0-or-later
static const char *pad_hint(const char *keyboard, const char *action) {
	static char hint[96];
	if (!is_joyst_mode) return keyboard;
	snprintf(hint,sizeof(hint),"%s   %s      %s   Back",pad_label(sdl_controller_,SOUTH),action,pad_label(sdl_controller_,EAST));
	return hint;
}

static void draw_gamepad_menu(void) {
	static const char *const actions[PAD_ACTIONS]={
		"Unassigned","Crouch / Down","Jump / Up","Action / Grab","Move left","Move right",
		"Pause","Quicksave","Quickload","Next graphics pack","Next filter","Rewind (assist)","Retry (on death)"
	};
	int rows=PAD_INPUTS+1;
	if (menu_control_y) pad_row=(pad_row+rows+(menu_control_y>0?1:-1))%rows;
	bool clicked=false;
	for (int i=0;i<rows;i++) {
		int y=79+24*i;
		rect_type hit={y/2,47,(y+24)/2,273};
		if (have_mouse_input && is_mouse_over_rect(&hit)) {
			pad_row=i;
			clicked=mouse_clicked;
		}
	}
	if (pad_row==PAD_INPUTS) {
		if (pressed_enter || clicked) {
			reset_pad_map();
			were_settings_changed=true;
		}
	} else if (pressed_enter || clicked || menu_control_x) {
		int dir=clicked ? (mouse_x<155?-1:1) : menu_control_x<0?-1:1;
		pad_map[pad_row]=(pad_map[pad_row]+PAD_ACTIONS+dir)%PAD_ACTIONS;
		memset(pad_state,0,sizeof(pad_state));
		were_settings_changed=true;
	}
	paint(0,0,640,400,NAVY);
	caption(320,27,UI_TITLE,IVORY,"Gamepad",true);
	caption(320,57,UI_SMALL,MUTED,sdl_controller_ ?
		"D-pad moves    /    Start pauses    /    Menu buttons stay fixed" :
		"No gamepad connected    /    Showing Xbox button names",true);
	for (int i=0;i<rows;i++) {
		int y=79+i*24;
		bool selected=pad_row==i;
		paint(94,y,452,23,selected?0x303044:PANEL);
		if (selected) paint(94,y,3,23,GOLD);
		if (i==PAD_INPUTS) {
			caption(320,y+11,UI_BOLD,selected?GOLD:MUTED,"Restore default bindings",true);
			continue;
		}
		caption(120,y+11,UI_BOLD,selected?GOLD:IVORY,pad_label(sdl_controller_,i),false);
		caption(263,y+11,UI_BOLD,selected?GOLD:MUTED,"<",true);
		caption(382,y+11,UI_BODY,selected?IVORY:MUTED,actions[pad_map[i]],true);
		caption(501,y+11,UI_BOLD,selected?GOLD:MUTED,">",true);
	}
	paint(0,362,640,38,PANEL);
	caption(320,381,UI_SMALL,MUTED,pad_hint("Left / Right   Change      Esc   Back",pad_row==PAD_INPUTS?"Reset":"Change"),true);
}
