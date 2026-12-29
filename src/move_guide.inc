// SPDX-License-Identifier: GPL-3.0-or-later
// All drawing uses the menu's 640x400 surface. Mouse rectangles are logical.
enum { GUIDE_MOVE, GUIDE_LEDGE, GUIDE_COMBAT, GUIDE_PAGES };
static int guide_page;

static void open_move_guide(void) {
	guide_page=GUIDE_MOVE;
	if (!home) {
		if (Kid.sword==sword_2_drawn) guide_page=GUIDE_COMBAT;
		else if (Kid.action==actions_2_hang_climb || Kid.action==actions_3_in_midair ||
		         Kid.action==actions_4_in_freefall || Kid.action==actions_6_hang_straight)
			guide_page=GUIDE_LEDGE;
	}
	drawn_menu=MENU_GUIDE;
	clear_menu_controls();
}

static const char *guide_key(int scancode, const char *fallback) {
	// Arrows and Shift always work alongside the player's configured keys.
	load_menu_type();
	const char *name=SDL_GetScancodeName(scancode);
	if (!*name || strlen(name)>12 || scancode==SDL_SCANCODE_LSHIFT || scancode==SDL_SCANCODE_RSHIFT)
		return fallback;
	int width=0;
	for (const char *p=name; *p; p++) {
		if (*p<32 || *p>126) return fallback;
		width+=menu_font ? advance[UI_SMALL][*p-32] : 8;
	}
	if (width>88) return fallback;
	return name;
}

static const char *guide_binding(int action,int key,const char *fallback,const char *dpad) {
	if (!is_joyst_mode) return guide_key(key,fallback);
	for (int i=0;i<PAD_INPUTS;i++)
		if (pad_map[i]==action) return pad_label(sdl_controller_,i);
	return dpad;
}

static void guide_row(int index,const char *title,const char *detail,const char *binding) {
	int y=101+54*index;
	paint(28,y,584,50,PANEL);
	caption(44,y+14,UI_BOLD,IVORY,title,false);
	caption(44,y+34,UI_SMALL,MUTED,detail,false);
	paint(402,y+9,1,32,RULE);
	caption(507,y+24,UI_SMALL,GOLD,binding,true);
}

static void draw_move_guide(void) {
	const char *tabs[]={"Movement","Ledges","Sword fighting"};
	const char *up=guide_binding(PAD_UP,key_up,"Up","D-pad Up");
	const char *down=guide_binding(PAD_DOWN,key_down,"Down","D-pad Down");
	const char *action=guide_binding(PAD_ACTION,key_action,"Shift",NULL);
	const bool unbound=!action;
	if (unbound) action="Unassigned";
	char horizontal[64],vertical[64],step[64],release[64];
	if (is_joyst_mode) SDL_strlcpy(horizontal,"D-pad Left / Right",sizeof(horizontal));
	else snprintf(horizontal,sizeof(horizontal),"%s / %s",guide_key(key_left,"Left"),guide_key(key_right,"Right"));
	snprintf(vertical,sizeof(vertical),"%s / %s",up,down);
	snprintf(step,sizeof(step),"%s + direction",action);
	snprintf(release,sizeof(release),"Release %s",action);
	if (menu_control_x || menu_control_y || pressed_enter) {
		int dir=(menu_control_x<0 || menu_control_y<0)?-1:1;
		guide_page=(guide_page+dir+GUIDE_PAGES)%GUIDE_PAGES;
	}
	paint(0,0,640,400,NAVY);
	caption(320,28,UI_TITLE,IVORY,"How to play",true);
	rect_type back={6,14,23,66};
	bool hover=have_mouse_input && is_mouse_over_rect(&back);
	caption(32,28,UI_BOLD,hover?IVORY:GOLD,"< Back",false);
	if (hover && mouse_clicked) {
		drawn_menu=0;
		return;
	}
	caption(552,28,UI_SMALL,MUTED,is_joyst_mode?"Gamepad":"Keyboard",true);
	for (int i=0;i<GUIDE_PAGES;i++) {
		int x=28+i*196;
		rect_type hit={28,x/2,46,(x+192)/2};
		if (mouse_clicked && is_mouse_over_rect(&hit)) guide_page=i;
	}
	for (int i=0;i<GUIDE_PAGES;i++) {
		int x=28+i*196;
		bool selected=i==guide_page;
		paint(x,56,192,36,selected?0x303044:PANEL);
		if (selected) paint(x,90,192,2,GOLD);
		caption(x+96,73,UI_BOLD,selected?GOLD:MUTED,tabs[i],true);
	}
	const char *tip;
	switch (guide_page) {
	case GUIDE_LEDGE:
		guide_row(0,"Running jump","Press as you run towards the gap.",up);
		guide_row(1,"Catch a ledge","Hold while falling past the edge.",action);
		guide_row(2,"Pull yourself up","Press while hanging from a ledge.",up);
		guide_row(3,"Drop down","Check the landing before you let go.",unbound?action:release);
		tip="Hold on until you are ready to climb.";
		break;
	case GUIDE_COMBAT:
		guide_row(0,"Advance or retreat","Move closer or step out of reach.",horizontal);
		guide_row(1,"Parry","Block as your opponent strikes.",up);
		guide_row(2,"Strike","Attack when your opponent is in reach.",action);
		guide_row(3,"Put away your sword","Lower your weapon to leave combat.",down);
		tip="After a successful parry, strike back immediately.";
		break;
	default:
		guide_row(0,"Turn and run","Face a direction, then hold it to run.",horizontal);
		guide_row(1,"Careful step","Hold the action button and tap forward.",unbound?action:step);
		guide_row(2,"Jump or crouch","Jump straight up or duck under an obstacle.",vertical);
		guide_row(3,"Pick up an item","Stand beside a potion or sword to take it.",action);
		tip="Try a careful step to line up a jump at the edge.";
	}
	caption(320,336,UI_SMALL,GOLD,unbound?"Assign Action / Grab in Settings > Gamepad.":tip,true);
	paint(0,362,640,38,PANEL);
	paint(0,362,640,1,RULE);
	caption(320,381,UI_SMALL,MUTED,pad_hint("Left / Right   Change page      Esc   Back","Next page"),true);
}
