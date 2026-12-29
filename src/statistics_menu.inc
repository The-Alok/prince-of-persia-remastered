// SPDX-License-Identifier: GPL-3.0-or-later
#include "achievement_menu.inc"
static const PlayerStats *records;
static int stats_page;
static bool stats_saved;

static void open_statistics(void) {
	records=stats_read();
	stats_saved=stats_flush();
	stats_page=0;
	badge_cursor=0;
	drawn_menu=MENU_STATS;
}

static void draw_totals(void) {
	static const char *labels[]={"Play time","Rooms explored","Levels cleared","Enemies defeated","Potions collected","Deaths"};
	static const byte icons[][9]={
		{255,66,102,60,24,36,90,126,255},
		{60,66,129,153,165,165,165,165,255},
		{64,126,127,126,64,64,64,64,224},
		{129,195,102,36,24,90,36,90,129},
		{60,24,24,36,66,129,189,126,60},
		{60,126,255,153,153,255,36,126,90}
	};
	unsigned rooms=0;
	for (int i=0;i<STATS_LEVELS;i++) rooms+=rooms_seen(records->rooms[i]);
	unsigned values[]={records->ticks/BASE_FPS,rooms,records->clears,records->enemies,records->potions,records->deaths};
	for (int i=0;i<6;i++) {
		int x=32+i%3*194,y=108+i/3*114;
		paint(x,y,188,106,PANEL);
		for (int j=0;j<9;j++) for (int k=0;k<8;k++)
			if (icons[i][j]&(128>>k)) paint(x+86+k*2,y+12+j*2,2,2,GOLD);
		char value[32];
		unsigned n=values[i];
		if (!i) snprintf(value,sizeof(value),"%02u:%02u:%02u",n/3600,n/60%60,n%60);
		else snprintf(value,sizeof(value),"%u",n);
		caption(x+94,y+55,UI_TITLE,IVORY,value,true);
		caption(x+94,y+86,UI_SMALL,MUTED,labels[i],true);
	}
	caption(320,345,UI_SMALL,MUTED,use_custom_levelset?"This levelset   /   All saves":"Original campaign   /   All saves",true);
}

static void draw_records(void) {
	for (int col=0;col<2;col++) {
		int x=32+col*294;
		caption(x+43,115,UI_SMALL,GOLD,"Level",true);
		caption(x+130,115,UI_SMALL,GOLD,"Rooms",true);
		caption(x+223,115,UI_SMALL,GOLD,"Best time",true);
		for (int row=0;row<7;row++) {
			int i=col*7+row,y=131+row*28;
			char text[32];
			if (!(row%2)) paint(x,y,282,27,PANEL);
			snprintf(text,sizeof(text),"%02d",i+1);
			caption(x+43,y+13,UI_BOLD,IVORY,text,true);
			snprintf(text,sizeof(text),"%d",rooms_seen(records->rooms[i]));
			caption(x+130,y+13,UI_BODY,MUTED,text,true);
			unsigned t=records->best[i];
			if (t) snprintf(text,sizeof(text),"%02u:%02u.%u",t/3600,t/60%60,t%60/6);
			else strcpy(text,"--");
			caption(x+223,y+13,UI_BOLD,t?GOLD:MUTED,text,true);
		}
	}
	caption(320,345,UI_SMALL,MUTED,"Best times require a full level without loading or rewinding.",true);
}

static void draw_statistics(void) {
	paint(0,0,640,400,NAVY);
	caption(320,28,UI_TITLE,IVORY,"Statistics",true);
	rect_type back={6,14,23,66};
	bool hover=have_mouse_input && is_mouse_over_rect(&back);
	caption(32,28,UI_BOLD,hover?IVORY:GOLD,"< Back",false);
	if (hover && mouse_clicked) { drawn_menu=0; return; }
	static const char *tabs[]={"Lifetime totals","Level records","Achievements"};
	if (pressed_enter) stats_page=(stats_page+1)%3;
	else if (stats_page==2) {
		if (menu_control_y) badge_cursor=(badge_cursor+6)%BADGE_COUNT;
		if (menu_control_x) {
			badge_cursor+=menu_control_x<0?-1:1;
			if (badge_cursor<0) { stats_page=1; badge_cursor=0; }
			if (badge_cursor>=BADGE_COUNT) { stats_page=0; badge_cursor=0; }
		}
	} else if (menu_control_x || menu_control_y) {
		stats_page=(stats_page+(menu_control_x<0 || menu_control_y<0?2:1))%3;
	}
	if (mouse_clicked && have_mouse_input && mouse_y>=28 && mouse_y<46 &&
	    mouse_x>=16 && mouse_x<304) stats_page=(mouse_x-16)/96;
	for (int i=0;i<3;i++) {
		int x=32+192*i;
		paint(x,56,190,36,stats_page==i?0x303044:PANEL);
		paint(x,90,190,2,stats_page==i?GOLD:RULE);
		caption(x+95,73,UI_BOLD,stats_page==i?GOLD:MUTED,tabs[i],true);
	}
	if (stats_page==2) draw_badges();
	else if (stats_page==1) draw_records();
	else draw_totals();
	paint(0,362,640,38,PANEL);
	const char *hint=stats_page==2?"Arrows   Browse badges      Enter   Next page      Esc   Back":
		"Left / Right   Change page      Esc   Back";
	caption(320,381,UI_SMALL,stats_saved?MUTED:GOLD,stats_saved?
	        pad_hint(hint,stats_page==2?"Next page     D-pad   Browse":"Next page"):
	        "Statistics unavailable on disk. Changes are temporary.",true);
}
