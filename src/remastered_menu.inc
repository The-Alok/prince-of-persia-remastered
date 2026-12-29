// SPDX-License-Identifier: GPL-3.0-or-later
// The overlay is 640x400. Only mouse hit testing uses logical 320x200 units.
static SDL_Surface *menu_font;
static Uint8 advance[4][95];
static bool font_checked;
static int latest;
static int home_index, mode_cursor;
static enum game_mode new_mode;

static void menu_art_free(void) {
	SDL_FreeSurface(menu_font);
	menu_font = NULL;
}

static void load_menu_type(void) {
	if (font_checked) return;
	font_checked = true;
	SDL_Surface *src = IMG_Load(locate_file("doc/images/launcher-type.png"));
	if (src && src->w == 1024 && src->h == 480)
		menu_font = SDL_ConvertSurfaceFormat(src, SDL_PIXELFORMAT_RGBA32, 0);
	SDL_FreeSurface(src);
	if (!menu_font) return;
	atexit(menu_art_free);
	for (int f=0; f<4; f++) for (int i=0; i<95; i++) {
		Uint8 *p = (Uint8*)menu_font->pixels + (40*(3*f+i/32)+39)*menu_font->pitch + 128*(i%32);
		advance[f][i] = p[0];
	}
}

static void paint(int x, int y, int w, int h, unsigned rgb) {
	SDL_Rect r = {x,y,w,h};
	SDL_FillRect(overlay_surface, &r, SDL_MapRGB(overlay_surface->format,rgb>>16,rgb>>8,rgb));
}

static void caption(int x, int y, int f, int color, const char *s, bool center) {
	load_menu_type();
	if (!menu_font) {
		rect_type r = {(y-8)/2, center ? 0 : x/2, (y+12)/2, center ? x : 320};
		show_text_with_color(&r,center ? halign_center : halign_left,valign_middle,s,color_15_brightwhite);
		return;
	}
	SDL_SetSurfaceColorMod(menu_font,color>>16,color>>8,color);
	if (center) {
		int w=0;
		for (const char *p=s; *p; ++p) if (*p>=32 && *p<=126) w+=advance[f][*p-32];
		x-=w/2;
	}
	for (; *s; ++s) {
		int i=(unsigned char)*s-32;
		if (i<0 || i>=95) continue;
		SDL_Rect src={32*(i%32),40*(3*f+i/32),MIN(32,advance[f][i]+1),39}, dst={x,y-(f==UI_TITLE?18:9),32,39};
		SDL_BlitSurface(menu_font,&src,overlay_surface,&dst);
		x+=advance[f][i];
	}
}

static int type_width(int font,const char *text) {
	load_menu_type();
	int width=0;
	for (;*text;text++) if (*text>=32 && *text<=126)
		width+=menu_font?advance[font][*text-32]:8;
	return width;
}

static bool hover_box(int x,int y,int w,int h) {
	return have_mouse_input && mouse_x*2>=x && mouse_x*2<x+w && mouse_y*2>=y && mouse_y*2<y+h;
}

static bool menu_list(int x,int y,int w,int step,int count,int *selected) {
	if (menu_control_y && !have_mouse_input) {
		play_menu_sound(sound_21_loose_shake_2);
		if (menu_control_y < -1) *selected=0;
		else if (menu_control_y > 1) *selected=count-1;
		else *selected=(*selected+count+menu_control_y)%count;
	}
	if (!hover_box(x,y,w,count*step)) return false;
	*selected=(mouse_y*2-y)/step;
	return mouse_clicked;
}

static void list_row(int x,int y,int w,int h,const char *name,const char *hint,bool focus) {
	if (focus) {
		paint(x,y,w,h-2,0x303044);
		paint(x,y,3,h-2,GOLD);
	}
	caption(x+14,y+h/2,UI_BOLD,focus?GOLD:IVORY,name,false);
	caption(x+w-16-type_width(UI_SMALL,hint),y+h/2,UI_SMALL,focus?GOLD:MUTED,hint,false);
}

static const char *pad_hint(const char *keyboard, const char *action) {
	static char hint[96];
	if (!is_joyst_mode) return keyboard;
	snprintf(hint,sizeof(hint),"%s   %s      %s   Back",pad_label(sdl_controller_,SOUTH),action,pad_label(sdl_controller_,EAST));
	return hint;
}

static void footer(const char *keys) {
	paint(0,362,640,38,PANEL);
	paint(0,362,640,1,RULE);
	caption(320,381,UI_SMALL,MUTED,pad_hint(keys,"Select"),true);
}

static bool back_link(void) {
	bool hover=hover_box(14,6,90,40);
	caption(24,26,UI_BOLD,hover?IVORY:GOLD,"< Back",false);
	return hover && mouse_clicked;
}


#include "move_guide.inc"

static void diamond(int x,int y,int r,int color) {
	for (int k=-r;k<=r;k++) {
		int w=r-abs(k);
		paint(x-w,y+k,2*w+1,1,color);
	}
}

// Original skyline, composed in layers. No gameplay random numbers or timers.
static void palace_tower(int x,int y,int r,int color) {
	paint(x-r,y,2*r,362-y,color);
	paint(x-r-4,y,2*r+8,5,color);
	paint(x-1,y-r-17,2,18,color);
	diamond(x,y-r-16,2,GOLD);
	for (int j=0;j<r;j++) {
		int w=r;
		while (w*w+j*j>r*r) --w;
		paint(x-w,y-j,2*w,1,color);
	}
	paint(x-r-2,y+7,2*r+4,1,0x977453);
	for (int i=x-r+6;i<x+r-3;i+=10) {
		paint(i,y+17,4,13,0xda935c);
		paint(i+1,y+15,2,13,0xffdb89);
	}
}

static void skyline(void) {
	for (int i=0;i<160;i++) {
		int c=((16+i*139/160)<<16) | ((31+i*59/160)<<8) | (63+i*44/160);
		paint(310,i*2,330,2,c);
	}
	Uint32 phase=SDL_GetTicks()/180;
	for (int i=0;i<75;i++) {
		int x=316+(i*73)%322,y=21+(i*i*13+7*i)%155;
		int sparkle=(phase+i*7)%29;
		diamond(x,y,sparkle<3 ? 2-abs(sparkle-1) : 0,sparkle<3 ? IVORY : MUTED);
	}
	for (int i=-46;i<=46;i++) {
		int w=46;
		while (w*w+i*i>46*46) --w;
		paint(492-w,114+i,2*w,1,0xffdfa0);
	}
	for (int i=0;i<17;i++) {
		int h=56+(i*37)%62;
		paint(310+i*20,330-h,22,h,0x493958);
	}
	palace_tower(381,211,28,0x312e4c);
	palace_tower(553,190,13,0x373151);
	palace_tower(590,225,23,0x302d4b);
	palace_tower(424,179,11,0x19223c);
	palace_tower(478,232,51,0x19223c);
	palace_tower(552,259,15,0x131f35);
	palace_tower(350,264,23,0x141f37);
	for (int i=0;i<14;i++) {
		int x=312+24*i,y=323-(i*43)%36;
		paint(x,y,26,365-y,NAVY);
		paint(x-2,y,30,3,0x283550);
		for (int j=0;j<3;j++) if ((j+i)%3) paint(x+4+6*j,y+11,3,6,0xaf754e);
	}
	// Pointed arch and gold inlay around the night view.
	for (int y=0;y<362;y++) {
		int w=0;
		if (y>=24) {
			int t=MIN(y-24,130);
			w=1+141*t*(260-t)/16900;
			paint(474-w,y,2,1,GOLD);
			paint(472+w,y,2,1,GOLD);
		}
		paint(310,y,164-w,1,NAVY);
		paint(474+w,y,166-w,1,NAVY);
	}
	diamond(474,22,5,GOLD);
	for (int x=332;x<=616;x+=284) {
		paint(x-6,154,13,5,GOLD);
		paint(x-5,162,11,2,GOLD);
	}
}

enum { HOME_CONTINUE, HOME_NEW, HOME_LOAD, HOME_SETTINGS, HOME_TRIALS, HOME_EXTRAS, HOME_QUIT,
       HOME_GUIDE, HOME_STATS, HOME_INTRO, HOME_CREDITS, HOME_BACK };
static const char *home_labels[]={"Continue","New game","Load game","Settings","Time trials","Extras","Quit game",
                                  "How to play","Statistics","Original intro","Credits","Back"};

#include "trial_menu.inc"

static void find_latest(void) {
	latest=0;
#ifdef USE_QUICKSAVE
	uint32_t newest=0;
	for (int i=0;i<AUTO_SLOT;i++) {
		if (manual_slot_read(i+1,&cards[i])==1 && cards[i].sequence>newest) {
			newest=cards[i].sequence;
			latest=i+1;
		}
	}
#endif
}

static void choose_home(int action) {
	switch (action) {
#ifdef USE_QUICKSAVE
		case HOME_CONTINUE: pending_slot=-latest; need_close_menu=true; break;
		case HOME_LOAD: open_slots(false); break;
#endif
		case HOME_NEW:
			if (use_custom_levelset) need_close_menu=true;
			else { mode_cursor=1; drawn_menu=4; }
			break;
		case HOME_SETTINGS:
			pause_menu_clicked(&(pause_menu_item_type){.id=PAUSE_MENU_SETTINGS});
			break;
		case HOME_TRIALS:
			trial_read();
			drawn_menu=MENU_TRIALS;
			break;
		case HOME_EXTRAS: group=EXTRAS; home_index=HOME_GUIDE; break;
		case HOME_BACK: group=ROOT; home_index=HOME_EXTRAS; break;
		case HOME_INTRO: home_intro=true; need_close_menu=true; break;
		case HOME_CREDITS: drawn_menu=3; break;
		case HOME_STATS: open_statistics(); break;
		case HOME_GUIDE: open_move_guide(); break;
		case HOME_QUIT:
			current_dialog_box=DIALOG_CONFIRM_QUIT;
			current_dialog_text="Quit Prince of Persia Remastered?";
			break;
	}
}

static void close_group(void) {
	if (home) { group=ROOT; home_index=HOME_EXTRAS; }
	else pause_menu_clicked(&(pause_menu_item_type){.id=GROUP_BACK});
}

static const char *pack_name(void) {
	return num_available_paks?available_paks[graphics_pack_index].name:"Default";
}

static void room_preview(int y) {
	// Scale only the live 640x384 playfield. Menu and status pixels never
	// enter this pass. Rebuild from the clean source on every toggle.
	SDL_Surface *frame=onscreen_surface_;
#ifdef USE_LIGHTING
	if (compose_room_preview(frame,merged_surface,(SDL_GetTicks()-preview_start)/83))
		frame=merged_surface;
#endif
	paint(300,y-4,328,200,RULE);
	paint(302,y-2,324,196,NAVY);
	SDL_Rect src={0,0,640,384},dest={304,y,320,192};
	if (frame) SDL_BlitScaled(frame,&src,overlay_surface,&dest);
	for (int i=0;i<2;i++) for (int j=0;j<2;j++) {
		int x=300+326*i, edge=y-4+198*j;
		paint(x-i*11,edge,13,2,GOLD);
		paint(x,edge-j*11,2,13,GOLD);
	}
}

static void pause_side(void) {
	char text[100];
	int seconds=rem_min<0 ? -(rem_min+1)*60+(719-rem_tick)/12 : MAX(0,(rem_min-1)*60+(rem_tick+11)/12);
	snprintf(text,sizeof(text),"Level %02d     /     %02d:%02d     /     HP %d/%d",current_level,seconds/60,seconds%60,hitp_curr,hitp_max);
	if (trial_level) {
		char time[32];
		trial_time(time,sizeof(time),trial_ticks);
		snprintf(text,sizeof(text),"Time trial     /     Level %02d     /     %s",trial_level,time);
	}
	caption(464,55,UI_BOLD,GOLD,text,true);
	room_preview(84);
	caption(464,306,UI_BOLD,IVORY,pack_name(),true);
	snprintf(text,sizeof(text),"%s filter   /   %s",video_filter_name(),replaying?"Replay":trial_level?"Time trial":mode_names[active_mode]);
	caption(464,332,UI_SMALL,MUTED,text,true);
}

static enum menu_group pause_group(int id) {
	switch (id) {
		case PAUSE_MENU_MANUAL_SAVE: case PAUSE_MENU_MANUAL_LOAD:
		case PAUSE_MENU_SAVE_GAME: case PAUSE_MENU_LOAD_GAME: return SAVES;
		case PAUSE_MENU_GUIDE: case PAUSE_MENU_STATS: return EXTRAS;
		case GROUP_BACK: return group;
		default: return ROOT;
	}
}

static const char *pause_hint(int id) {
	int action=PAD_NONE;
	const char *key="";
	switch (id) {
		case PAUSE_MENU_SAVE_GAME: action=PAD_SAVE; key="F6"; break;
		case PAUSE_MENU_LOAD_GAME: return is_joyst_mode?pad_label(sdl_controller_,SOUTH):"F9";
		case PAUSE_MENU_REWIND: action=PAD_REWIND; key="F5"; break;
		case PAUSE_MENU_GUIDE: key="F1"; break;
		case PAUSE_MENU_MAP: key="M"; break;
		case PAUSE_MENU_RESTART_LEVEL: if (trial_level) { action=PAD_RETRY; key="F4"; } break;
		case PAUSE_EXTRAS: case PAUSE_SAVES: case PAUSE_MENU_SETTINGS: return ">";
	}
	if (!is_joyst_mode) return key;
	if (action!=PAD_NONE) for (int i=0;i<PAD_INPUTS;i++)
		if (pad_map[i]==action) return pad_label(sdl_controller_,i);
	return "";
}

static void draw_root_menu(void) {
	static const char *titles[]={"Paused","Save & load","Extras"};
	int ids[COUNT(pause_menu_items)+COUNT(home_labels)],count=0,selected=0;
	paint(0,0,640,400,NAVY);
	int top=88;
	if (home) {
		skyline();
		if (group==ROOT) {
			caption(158,51,UI_TITLE,IVORY,"Prince of Persia",true);
			paint(40,84,38,1,GOLD); paint(238,84,38,1,GOLD);
			caption(158,84,UI_BOLD,GOLD,"R E M A S T E R E D",true);
			top=110;
		}
		for (int i=0;i<COUNT(home_labels);i++) {
			if ((group==EXTRAS)!=(i>=HOME_GUIDE)) continue;
			if (i==HOME_TRIALS && use_custom_levelset) continue;
			if (!latest && (i==HOME_CONTINUE || i==HOME_LOAD)) continue;
			if (home_index==i) selected=count;
			ids[count++]=i;
		}
	} else {
		pause_side();
		for (int i=0;i<COUNT(pause_menu_items);i++) {
			pause_menu_item_type *item=&pause_menu_items[i];
			if (pause_group(item->id)!=group || (item->id==GROUP_BACK && group==ROOT)) continue;
			if (item->id==PAUSE_MENU_MANUAL_LOAD && !latest) continue;
			if (item->id==PAUSE_MENU_TRIAL_LEVELS && !trial_level) continue;
			if (item->id==PAUSE_MENU_MAP && !map_available()) continue;
			if (item->id==PAUSE_MENU_REWIND && !rewind_available()) continue;
			if (item->required && !*(byte*)item->required) continue;
			if (item->id==hovering_pause_menu_item) selected=count;
			ids[count++]=i;
		}
	}
	if (!home || group!=ROOT) {
		caption(152,43,UI_TITLE,IVORY,titles[group],true);
		paint(26,72,252,1,RULE);
		diamond(152,72,4,GOLD);
	}
	footer(home?"Enter   Select      Esc   Back":"Enter   Select      Esc   Back      F7   Filter      F8   Graphics");
	if (home) {
		caption(24,381,UI_SMALL,MUTED,pack_name(),false);
		caption(566,381,UI_SMALL,GOLD,"v" REMASTERED_VERSION,true);
	}
	int step=MIN(40,(354-top)/count);
	bool click=menu_list(26,top,252,step,count,&selected);
	for (int i=0;i<count;i++) {
		int id=ids[i],action=home?id:pause_menu_items[id].id;
		const char *name=home?home_labels[id]:pause_menu_items[id].text;
		const char *hint=home?(id==HOME_SETTINGS || id==HOME_EXTRAS?">":""):pause_hint(action);
		char label[48];
#ifdef USE_QUICKSAVE
		if (home && id==HOME_CONTINUE) {
			snprintf(label,sizeof(label),"Level %u",cards[latest-1].level_no);
			hint=label;
		}
#endif
		if (!home && trial_level && action==PAUSE_MENU_RESTART_LEVEL) name="Retry trial";
		list_row(26,top+i*step,252,step,name,hint,i==selected);
	}
	int id=ids[selected];
	if (home) home_index=id;
	else hovering_pause_menu_item=pause_menu_items[id].id;
	if (click || pressed_enter) {
		if (home) choose_home(id);
		else pause_menu_clicked(&pause_menu_items[id]);
	}
}

#include "statistics_menu.inc"

static void draw_credits(void) {
	paint(0,0,640,400,NAVY);
	caption(320,53,UI_TITLE,IVORY,"Credits",true);
	const char *lines[]={"Original game","Jordan Mechner","Remaster","The-Alok",
		"SDLPoP engine","David Nagy and contributors","Graphics pack reference","chanunnaki and the SDLPoP-PSP team"};
	for (int i=0;i<COUNT(lines);i++)
		caption(320,102+i/2*61+i%2*22,i%2?UI_BODY:UI_SMALL,i%2?IVORY:GOLD,lines[i],true);
	caption(320,364,UI_SMALL,MUTED,"Full credits in CREDITS.md     /     Back",true);
	if (pressed_enter || mouse_clicked) drawn_menu=0;
}

static const struct {
	enum game_mode mode;
	const char *clock, *first, *second, *third;
} choices[] = {
	{MODE_CLASSIC, "60 minutes", "Original movement and quirks", "Ctrl+G saves on eligible levels", "No quicksaves or autosaves"},
	{MODE_REMASTERED, "60 minutes", "Original movement, selected fixes", "Manual saves and quicksaves", "Autosave at each level start"},
	{MODE_ADVENTURE, "Unlimited time", "Explore at your own pace", "Manual saves and level autosaves", "No quickload time penalty"},
	{MODE_HARDCORE, "45 minutes", "Same fixes as Remastered", "No saves or level skips", "Level retries still allowed"},
	{MODE_CUSTOM, "Your settings", "Use your Gameplay and Mods options", "Adjust the rules in Settings", "before starting your run"}
};

static void draw_modes(void) {
	paint(0,0,640,400,NAVY);
	caption(320,43,UI_TITLE,IVORY,"New game",true);
	caption(320,78,UI_SMALL,MUTED,"Choose how to play",true);
	const int count=COUNT(choices);
	if (menu_control_y) mode_cursor=(mode_cursor+count+(menu_control_y>0?1:-1))%count;
	bool click=false;
	for (int i=0;i<count;i++) {
		int y=112+i*43;
		rect_type hit={y/2,14,(y+41)/2,128};
		if (have_mouse_input && is_mouse_over_rect(&hit)) {
			mode_cursor=i;
			click=mouse_clicked;
		}
	}
	for (int i=0;i<count;i++) {
		int y=112+i*43;
		bool focus=i==mode_cursor;
		if (focus) {
			paint(28,y,228,40,0x303044);
			paint(28,y,3,40,GOLD);
			diamond(238,y+20,4,GOLD);
		}
		caption(44,y+20,UI_BOLD,focus?GOLD:IVORY,mode_names[choices[i].mode],false);
	}
	int i=mode_cursor;
	paint(278,112,334,212,PANEL);
	paint(278,112,334,2,GOLD);
	caption(445,152,UI_TITLE,IVORY,choices[i].clock,true);
	caption(445,198,UI_BODY,MUTED,choices[i].first,true);
	caption(445,227,UI_BODY,MUTED,choices[i].second,true);
	caption(445,256,UI_BODY,MUTED,choices[i].third,true);
	if (choices[i].mode==MODE_REMASTERED) caption(445,296,UI_SMALL,GOLD,"Recommended",true);
	paint(0,362,640,38,PANEL);
	caption(320,381,UI_SMALL,MUTED,pad_hint("Enter   Start game      Esc   Back","Start game"),true);
	if (click || pressed_enter) {
		new_mode=choices[i].mode;
		need_close_menu=true;
	}
}
