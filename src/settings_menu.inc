// SPDX-License-Identifier: GPL-3.0-or-later
// The menu surface is 640x400. Only hover_box converts logical mouse positions.
static void settings_index(void) {
	int selected=0;
	for (int i=0;i<COUNT(settings_menu_items);i++)
		if (settings_menu_items[i].id==hovering_pause_menu_item) selected=i;
	bool click=menu_list(26,88,252,42,COUNT(settings_menu_items),&selected);
	hovering_pause_menu_item=settings_menu_items[selected].id;
	paint(0,0,640,400,NAVY);
	if (home) skyline();
	else pause_side();
	caption(152,43,UI_TITLE,IVORY,"Settings",true);
	paint(26,72,252,1,RULE);
	diamond(152,72,4,GOLD);
	for (int i=0;i<COUNT(settings_menu_items);i++) {
		pause_menu_item_type *item=&settings_menu_items[i];
		list_row(26,88+i*42,252,42,item->text,item->id==SETTINGS_MENU_BACK?"":">",i==selected);
	}
	footer("Enter   Select      Esc   Back");
	if (click || pressed_enter) pause_menu_clicked(&settings_menu_items[selected]);
}

static bool locked(setting_type *s) {
	return preset_locks(s) || (s->required && !*(byte*)s->required);
}

static const char *setting_value(setting_type *s,char *buf,size_t size) {
	int value=get_setting_value(s);
	switch (s->style) {
		case SETTING_STYLE_TOGGLE: return value?"On":"Off";
		case SETTING_STYLE_NUMBER: return print_setting_value_(s,value,buf,size);
		case SETTING_STYLE_KEY: return SDL_GetScancodeName(value);
		default: return ">";
	}
}

static void edit_setting(setting_type *s,int dir,bool select) {
	if (locked(s)) return;
	int value=get_setting_value(s);
	switch (s->style) {
		case SETTING_STYLE_TOGGLE:
			if (select || (dir && (dir>0)!=!!value)) turn_setting_on_off_with_sound(s,!value);
			break;
		case SETTING_STYLE_NUMBER:
			if (dir<0) decrease_setting(s,value);
			else if (dir>0 || select) {
				if (select && s->names_list && value>=s->max) {
					set_setting_value(s,s->min);
					were_settings_changed=true;
				} else increase_setting(s,value);
			}
			break;
		case SETTING_STYLE_TEXT_ONLY:
			if (!select) break;
			if (s->id==SETTING_RESET_ALL_SETTINGS) {
				current_dialog_box=DIALOG_RESTORE_DEFAULT_SETTINGS;
				current_dialog_text="Restore all settings to their default values?";
			} else if (s->id==SETTING_LEVEL_SETTINGS) current_dialog_box=DIALOG_SELECT_LEVEL;
			break;
	}
}

static void help_lines(int x,int y,int width,int rows,const char *text) {
	char line[256]={0};
	while (rows-- && *text) {
		int n=0,space=0;
		while (text[n] && text[n]!='\n' && n<sizeof(line)-1) {
			if (text[n]==' ') space=n;
			line[n]=text[n];
			line[n+1]=0;
			if (type_width(UI_SMALL,line)>width) { if (space) n=space; break; }
			n++;
		}
		line[n]=0;
		caption(x,y,UI_SMALL,MUTED,line,false);
		y+=17;
		text+=n;
		while (*text==' ' || *text=='\n') text++;
	}
}

static void setting_row(setting_type *s,int x,int y,int w,bool focus) {
	char buf[96]={0};
	const char *value=setting_value(s,buf,sizeof(buf));
	int width=type_width(UI_SMALL,value);
	bool disabled=locked(s);
	int color=disabled?0x8093ab:focus?GOLD:IVORY;
	paint(x,y,w,28,focus?0x303044:PANEL);
	if (focus) paint(x,y,3,28,GOLD);
	const char *name=s->text;
	if (s->id==SETTING_GRAPHICS_PACK) name="Pack";
	if (s->id==SETTING_USE_HARDWARE_ACCELERATION) name="Acceleration";
	if (s->id==SETTING_SCALING_TYPE) name="Filter";
	int font=type_width(UI_BOLD,name)+width+62>w?UI_SMALL:UI_BOLD;
	int center=x+w-23-width/2;
	caption(x+10,y+14,font,color,name,false);
	caption(center,y+14,UI_SMALL,disabled?0x8093ab:focus?GOLD:MUTED,value,true);
	if (!disabled && s->style==SETTING_STYLE_NUMBER) {
		caption(center-width/2-11,y+14,UI_SMALL,focus?GOLD:MUTED,"<",true);
		caption(x+w-11,y+14,UI_SMALL,focus?GOLD:MUTED,">",true);
	}
}

#include "gamepad_menu.inc"

void draw_settings_menu(void) {
	if (!controlled_area) { settings_index(); return; }
	if (active_settings_subsection==SETTINGS_MENU_CONTROLS) {
		if (gamepad_tab) draw_gamepad_menu();
		else draw_keyboard_menu();
		return;
	}
	settings_area_type *area=get_settings_area(active_settings_subsection);
	if (!area) return;
	bool side=active_settings_subsection==SETTINGS_MENU_GENERAL || active_settings_subsection==SETTINGS_MENU_VISUALS;
	int x=16,w=side?266:608,top=62,count=area->setting_count,sel=0;
	int rows=side?9:8;
	for (int i=0;i<count;i++) if (area->settings[i].id==highlighted_setting_id) sel=i;
	sel=MAX(0,MIN(count-1,sel+menu_control_y));
	scroll_position=MIN(sel,MAX(scroll_position,sel-rows+1));
	scroll_position=MIN(scroll_position,MAX(0,count-rows));
	bool click=false;
	int visible=MIN(rows,count-scroll_position);
	if (count>rows && mouse_clicked && hover_box(x+w-6,top,12,rows*30)) {
		scroll_position=(mouse_y*2-top)*(count-rows)/(rows*30-2);
		sel=scroll_position+MIN(rows-1,(mouse_y*2-top)/30);
	} else if (hover_box(x,top,w-6,visible*30) && !menu_control_scroll_y) {
		sel=scroll_position+(mouse_y*2-top)/30;
		click=mouse_clicked;
	}
	setting_type *s=&area->settings[sel];
	highlighted_setting_id=s->id;
	int dir=menu_control_x;
	if (click && s->style==SETTING_STYLE_NUMBER) {
		char buf[96]={0};
		int value_width=type_width(UI_SMALL,setting_value(s,buf,sizeof(buf)));
		dir=mouse_x*2<x+w-22-value_width/2?-1:1;
		click=false;
	}
	edit_setting(s,dir,pressed_enter || click);
	paint(0,0,640,400,NAVY);
	if (back_link()) { leave_settings_subsection(); return; }
	char label[80];
	snprintf(label,sizeof(label),"Level %d",menu_current_level);
	for (int i=0;i<COUNT(settings_menu_items);i++)
		if (active_settings_subsection==settings_menu_items[i].id)
			SDL_strlcpy(label,settings_menu_items[i].text,sizeof(label));
	caption(320,27,UI_TITLE,IVORY,label,true);
	snprintf(label,sizeof(label),"%d / %d",sel+1,count);
	caption(584,28,UI_SMALL,MUTED,label,true);
	for (int i=0;i<visible;i++) {
		int index=i+scroll_position;
		setting_row(&area->settings[index],x,top+30*i,w-6,index==sel);
	}
	if (count>rows) {
		int h=30*rows-2,thumb=h*rows/count;
		paint(x+w-3,top,3,h,RULE);
		paint(x+w-3,top+(h-thumb)*scroll_position/(count-rows),3,thumb,GOLD);
	}
	const char *help=preset_locks(s)?"These rules are fixed for this run. Choose Custom under New game to edit them.":s->explanation;
	if (side) {
		if (home) {
			paint(300,62,324,266,PANEL);
			paint(300,62,324,2,GOLD);
			caption(316,92,UI_BOLD,GOLD,s->text,false);
			help_lines(316,127,292,10,help);
			caption(462,302,UI_SMALL,MUTED,"Pause during play for a live room preview.",true);
		} else {
			room_preview(66);
			caption(304,282,UI_BOLD,GOLD,s->text,false);
			help_lines(304,305,320,3,help);
		}
	} else help_lines(24,315,592,3,help);
	footer("Left / Right   Change      Enter   Select      Esc   Back");
}
