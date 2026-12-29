// SPDX-License-Identifier: GPL-3.0-or-later
static bool controls_header(bool pad) {
	paint(0,0,640,400,NAVY);
	caption(320,24,UI_TITLE,IVORY,"Controls",true);
	if (back_link()) {
		leave_settings_subsection();
		return true;
	}
	for (int i=0;i<2;i++) {
		int x=158+i*164;
		bool hover=hover_box(x,44,160,28);
		paint(x,44,160,28,i==pad?0x303044:PANEL);
		if (i==pad) paint(x,70,160,2,GOLD);
		caption(x+80,57,UI_BOLD,i==pad?GOLD:hover?IVORY:MUTED,i?"Gamepad":"Keyboard",true);
		if (hover && mouse_clicked && i!=pad) {
			gamepad_tab=i!=0;
			pad_row=0;
			return true;
		}
	}
	return false;
}

static void controls_footer(const char *keys) {
	if (!is_joyst_mode) { footer(keys); return; }
	char hint[128];
	snprintf(hint,sizeof(hint),"%s / %s   Switch tab      %s   %s      %s   Back",
	         pad_label(sdl_controller_,LB),pad_label(sdl_controller_,RB),
	         pad_label(sdl_controller_,SOUTH),gamepad_tab?"Change":"Remap",pad_label(sdl_controller_,EAST));
	paint(0,362,640,38,PANEL);
	paint(0,362,640,1,RULE);
	caption(320,381,UI_SMALL,MUTED,hint,true);
}

static void bind_key(setting_type *s) {
	paint(94,115,452,170,NAVY);
	paint(94,115,452,2,GOLD);
	caption(320,154,UI_TITLE,IVORY,s->text,true);
	caption(320,203,UI_BODY,GOLD,"Press a key",true);
	caption(320,250,UI_SMALL,MUTED,"Esc   Cancel",true);
	update_screen();
	clear_menu_controls();
	clear_kbd_buf();
	last_any_key_scancode=0;
	while (!last_any_key_scancode) {
		SDL_Delay(5);
		process_events();
		if (mouse_button_clicked_right || joy_button_states[JOYINPUT_B]) break;
	}
	int code=last_any_key_scancode;
	if (code>0 && code<SDL_NUM_SCANCODES && code!=SDL_SCANCODE_ESCAPE) {
		set_setting_value(s,code);
		were_settings_changed=true;
	}
	joy_button_states[JOYINPUT_B]=0;
	last_any_key_scancode=0;
	clear_kbd_buf();
	clear_menu_controls();
}

static void draw_keyboard_menu(void) {
	if (controls_header(false)) return;
	const char *shortcuts[][2]={
		{"How to play","F1"},{"Retry","F4"},{"Rewind","F5"},{"Quicksave","F6"},
		{"Next filter","F7"},{"Graphics pack","F8"},{"Quickload (hold)","F9"},{"Exploration map","M"},{"Show time","Space"}
	};
	int sel=0;
	for (int i=0;i<COUNT(controls_settings);i++)
		if (controls_settings[i].id==highlighted_setting_id) sel=i;
	if (menu_control_y) sel=MAX(0,MIN((int)COUNT(controls_settings)-1,sel+menu_control_y));
	bool click=hover_box(20,82,294,270) && mouse_clicked;
	if (hover_box(20,82,294,270)) sel=(mouse_y*2-82)/30;
	highlighted_setting_id=controls_settings[sel].id;
	for (int i=0;i<COUNT(controls_settings);i++)
		setting_row(&controls_settings[i],20,82+30*i,294,i==sel);
	for (int i=0;i<COUNT(shortcuts);i++) {
		int y=82+30*i;
		paint(326,y,294,28,PANEL);
		caption(340,y+14,UI_SMALL,MUTED,shortcuts[i][0],false);
		caption(580,y+14,UI_BOLD,GOLD,shortcuts[i][1],true);
	}
	controls_footer("Enter   Remap key      Tab   Gamepad      Esc   Back");
	if (menu_control_x) {
		gamepad_tab=true;
		pad_row=0;
	} else if (pressed_enter || click) bind_key(&controls_settings[sel]);
}

static void disc(int cx,int cy,int radius,int color) {
	for (int y=-radius;y<=radius;y++) {
		int w=radius;
		while (w*w+y*y>radius*radius) w--;
		paint(cx-w,cy+y,2*w+1,1,color);
	}
}

static void controller_body(int focus) {
	// Offset sticks, shoulder switches and two tapered grips, drawn in menu pixels.
	for (int i=0;i<2;i++) {
		int x=i?368:234;
		paint(x,94,38,19,focus==(i?RT:LT)?GOLD:RULE);
		paint(x-5,104,48,10,focus==(i?RB:LB)?GOLD:MUTED);
	}
	for (int y=0;y<130;y++) {
		int half=82+MIN(y,18)+y/7;
		if (y>112) half-=(y-112)*(y-112)/22;
		int hole=y<78?0:42+(y-78)*4/5;
		int c=y<3?MUTED:y>125?RULE:0x3c5372;
		paint(320-half,114+y,half-hole,1,c);
		paint(320+hole,114+y,half-hole,1,c);
	}
	for (int i=0;i<2;i++) {
		int x=i?350:253,y=i?188:145;
		disc(x,y,21,0x1c2942);
		disc(x,y,17,focus==(i?RS:LS)?GOLD:MUTED);
		disc(x,y,14,NAVY);
		disc(x,y,10,RULE);
		paint(i?329:296,140,15,7,NAVY);
		paint(i?331:298,141,11,2,MUTED);
	}
	disc(320,125,7,NAVY);
	diamond(320,125,4,GOLD);
	disc(290,188,20,RULE);
	paint(284,171,12,34,NAVY);
	paint(273,182,34,12,NAVY);
	paint(286,174,8,28,0x7487a4);
	paint(276,184,28,8,0x7487a4);
	const int colors[]={0x85e6b5,0xff9284,0x94cfff,0xffdc81};
	const int dx[]={0,22,-22,0},dy[]={22,0,0,-22};
	for (int i=SOUTH;i<=NORTH;i++) {
		int x=388+dx[i],y=150+dy[i];
		disc(x,y,11,focus==i?GOLD:NAVY);
		const char *name=pad_label(sdl_controller_,i);
		if (pad_family_of(sdl_controller_)==PAD_PS) {
			static const char *symbols[]={"X","O","[]","^"};
			name=symbols[i];
		}
		caption(x,y,UI_SMALL,focus==i?NAVY:colors[i],name,true);
	}
}

static void draw_gamepad_menu(void) {
	if (controls_header(true)) return;
	static const char *actions[PAD_ACTIONS]={
		"Unassigned","Crouch","Jump","Grab / action","Move left","Move right",
		"Pause","Quicksave","Quickload (hold)","Graphics pack","Filter","Rewind","Retry"
	};
	static const int order[]={SOUTH,EAST,WEST,NORTH,RB,RT,LT,LB,LS,RS};
	static const int position[]={5,4,3,2,1,1,0,0,3,4};
	const int reset=PAD_INPUTS+COUNT(pad_settings);
	if (menu_control_y) pad_row=(pad_row+reset+1+(menu_control_y>0?1:-1))%(reset+1);
	bool click=false;
	for (int i=0;i<=reset;i++) {
		int b=i<PAD_INPUTS?order[i]:-1;
		int x=b<0?126:b==LT || b==LB || b==LS || b==RS?12:438;
		int y=b<0?258+25*(i-PAD_INPUTS):80+29*position[b];
		if (hover_box(x,y,b<0?388:190,b<0?25:28)) {
			pad_row=i;
			click=mouse_clicked;
		}
	}
	int focus=pad_row<PAD_INPUTS?order[pad_row]:-1;
	if (pad_row==reset) {
		if (pressed_enter || click) { reset_pad_map(); were_settings_changed=true; }
	} else if (focus>=0) {
		if (pressed_enter || click || menu_control_x) {
			int dir=menu_control_x<0?-1:1;
			pad_map[focus]=(pad_map[focus]+PAD_ACTIONS+dir)%PAD_ACTIONS;
			memset(pad_state,0,sizeof(pad_state));
			were_settings_changed=true;
		}
	} else {
		setting_type *s=&pad_settings[pad_row-PAD_INPUTS];
		int dir=menu_control_x;
		if (click && s->style==SETTING_STYLE_NUMBER) { dir=mouse_x<235?-1:1; click=false; }
		edit_setting(s,dir,pressed_enter || click);
	}
	controller_body(focus);
	for (int b=0;b<PAD_INPUTS;b++) {
		int x=b==LT || b==LB || b==LS || b==RS?12:438, y=80+29*position[b];
		bool selected=focus==b;
		paint(x,y,190,27,selected?0x303044:PANEL);
		if (selected) paint(x,y,3,27,GOLD);
		caption(x+10,y+13,UI_SMALL,selected?GOLD:IVORY,pad_label(sdl_controller_,b),false);
		caption(x+181-type_width(UI_SMALL,actions[pad_map[b]]),y+13,UI_SMALL,selected?GOLD:MUTED,actions[pad_map[b]],false);
	}
	caption(107,151,UI_SMALL,MUTED,"D-pad / sticks     Move",true);
	caption(107,238,UI_SMALL,MUTED,"Start / Back     Pause",true);
	caption(320,227,UI_SMALL,GOLD,sdl_controller_?"Connected":"Xbox layout",true);
	for (int i=0;i<COUNT(pad_settings);i++) {
		setting_type *s=&pad_settings[i];
		char buf[32]={0};
		list_row(126,258+i*25,388,25,s->text,setting_value(s,buf,sizeof(buf)),pad_row==PAD_INPUTS+i);
	}
	list_row(126,333,388,25,"Restore gamepad bindings","",pad_row==reset);
	controls_footer("Up / Down   Choose      Left / Right   Change      Tab   Keyboard      Esc   Back");
}
