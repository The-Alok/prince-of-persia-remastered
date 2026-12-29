// SPDX-License-Identifier: GPL-3.0-or-later
static const char *const medal_name[]={"Gold","Silver","Bronze","Finished"};
static const unsigned medal_color[]={GOLD,0xc7dbea,0xe19a70,MUTED};
static int trial_cursor, result_cursor;
static bool trial_showing_result, retry_result;

static void trial_time(char *s,size_t n,Uint32 ticks) {
	snprintf(s,n,"%02u:%02u.%02u",ticks/3600,ticks/60%60,(ticks%60)*100/60);
}

static void medal_icon(int x,int y,int rank) {
	unsigned color=medal_color[rank];
	paint(x-6,y-10,5,7,0x668dc7);
	paint(x+2,y-10,5,7,0x668dc7);
	for (int j=-6;j<=6;j++) {
		int w=abs(j)<3?6:abs(j)<5?5:abs(j)==5?4:2;
		paint(x-w,y+3+j,2*w+1,1,color);
	}
	diamond(x,y+3,3,NAVY);
}

void draw_trial_clock(void) {
	// The timer stays in the top margin, away from the player and HUD.
	int ax=2*calc_screen_x_coord(2*Kid.x-116);
	int x=ax>440 && Kid.y<70 ? 10 : 478;
	SDL_Rect box={x,8,152,28};
	surface_type *prev=current_target_surface;
	current_target_surface=overlay_surface;
	paint(x,8,152,28,NAVY);
	paint(x,8,3,28,GOLD);
	char text[36];
	snprintf(text,sizeof(text),"L%02d",trial_level);
	caption(x+27,22,UI_SMALL,GOLD,text,true);
	paint(x+50,14,1,16,RULE);
	trial_time(text,sizeof(text),trial_ticks);
	caption(x+101,22,UI_BOLD,IVORY,text,true);
	current_target_surface=prev;
	SDL_BlitSurface(overlay_surface,&box,merged_surface,&box);
}

static void draw_trial_picker(void) {
	char text[64];
	paint(0,0,640,400,NAVY);
	caption(320,32,UI_TITLE,IVORY,"Time trials",true);
	rect_type back={6,12,25,66};
	bool hover=have_mouse_input && is_mouse_over_rect(&back);
	caption(26,32,UI_BOLD,hover?IVORY:GOLD,"< Back",false);
	if (hover && mouse_clicked) { drawn_menu=0; return; }
	if (menu_control_y) trial_cursor=(trial_cursor+14+(menu_control_y<0?-1:1))%14;
	if (menu_control_x) trial_cursor=(trial_cursor+7)%14;
	bool clicked=false;
	for (int i=0;i<14;i++) {
		int x=24+(i/7)*180,y=76+(i%7)*34;
		rect_type hit={y/2,x/2,(y+32)/2,(x+176)/2};
		if (have_mouse_input && is_mouse_over_rect(&hit)) {
			trial_cursor=i;
			clicked=mouse_clicked;
		}
	}
	for (int i=0;i<14;i++) {
		int x=24+(i/7)*180,y=76+(i%7)*34;
		bool focus=i==trial_cursor;
		Uint32 best=trial_best(i+1);
		paint(x,y,176,32,focus?0x303044:PANEL);
		if (focus) paint(x,y,3,32,GOLD);
		snprintf(text,sizeof(text),"L%02d",i+1);
		caption(x+27,y+16,UI_BOLD,focus?GOLD:IVORY,text,true);
		if (best) trial_time(text,sizeof(text),best);
		else strcpy(text,"--:--.--");
		caption(x+99,y+16,UI_SMALL,best?IVORY:MUTED,text,true);
		int rank=trial_medal(i+1,best);
		if (rank<3) medal_icon(x+157,y+16,rank);
		else if (focus) diamond(x+157,y+16,4,GOLD);
	}
	int level_no=trial_cursor+1;
	paint(394,76,222,236,PANEL);
	paint(394,76,222,2,GOLD);
	snprintf(text,sizeof(text),"Level %02d",level_no);
	caption(505,104,UI_TITLE,IVORY,text,true);
	caption(505,134,UI_SMALL,MUTED,"Medal targets",true);
	for (int r=0;r<3;r++) {
		int y=169+34*r;
		medal_icon(419,y,r);
		caption(438,y,UI_BOLD,medal_color[r],medal_name[r],false);
		trial_time(text,sizeof(text),trial_target(level_no,r));
		caption(560,y,UI_BODY,IVORY,text,true);
	}
	paint(408,260,194,1,RULE);
	caption(505,285,UI_BOLD,GOLD,is_joyst_mode?"Pause to retry":"F4   Instant retry",true);
	caption(320,337,UI_SMALL,trial_saved?MUTED:GOLD,trial_saved?
		"One level   /   No saves or rewind   /   Campaign unaffected":
		"Trial records unavailable on disk. Times are temporary.",true);
	paint(0,362,640,38,PANEL);
	caption(320,381,UI_SMALL,IVORY,pad_hint("Arrows   Choose level      Enter   Start      Esc   Back","Start trial"),true);
	if (clicked || pressed_enter) {
		trial_level=level_no;
		new_mode=MODE_ADVENTURE;
		need_close_menu=true;
	}
}

static void draw_trial_result(void) {
	char text[80],time[40];
	int rank=trial_medal(trial_level,trial_ticks);
	bool improved=!trial_previous || trial_ticks<trial_previous;
	paint(0,0,640,400,NAVY);
	snprintf(text,sizeof(text),"Level %02d complete",trial_level);
	caption(320,44,UI_TITLE,IVORY,text,true);
	paint(112,78,416,171,PANEL);
	paint(112,78,416,2,medal_color[rank]);
	if (rank<3) medal_icon(273,107,rank);
	caption(320,107,UI_BOLD,medal_color[rank],medal_name[rank],true);
	trial_time(time,sizeof(time),trial_ticks);
	caption(320,148,UI_TITLE,IVORY,time,true);
	if (trial_previous) {
		trial_time(time,sizeof(time),trial_previous);
		snprintf(text,sizeof(text),"Previous best    %s",time);
	} else strcpy(text,"First finish");
	caption(320,184,UI_SMALL,MUTED,text,true);
	if (trial_previous && trial_ticks!=trial_previous) {
		trial_time(time,sizeof(time),improved?trial_previous-trial_ticks:trial_ticks-trial_previous);
		snprintf(text,sizeof(text),"%s   %s",time,improved?"faster":"behind best");
	} else strcpy(text,improved?"New personal best":"Personal best matched");
	caption(320,219,UI_BOLD,GOLD,trial_saved?text:"Record could not be saved",true);
	if (menu_control_x || menu_control_y) result_cursor^=1;
	bool clicked=false;
	for (int i=0;i<2;i++) {
		rect_type hit={141,56+i*106,163,156+i*106};
		if (have_mouse_input && is_mouse_over_rect(&hit)) {
			result_cursor=i;
			clicked=mouse_clicked;
		}
	}
	for (int i=0;i<2;i++) {
		int x=112+i*212;
		paint(x,282,200,44,result_cursor==i?0x303044:PANEL);
		if (result_cursor==i) paint(x,282,3,44,GOLD);
		caption(x+100,304,UI_BOLD,result_cursor==i?GOLD:IVORY,i?"Choose level":"Retry",true);
	}
	caption(320,373,UI_SMALL,MUTED,pad_hint("Enter   Select      Esc   Choose level","Select"),true);
	if (pressed_enter || clicked) {
		retry_result=result_cursor==0;
		need_close_menu=true;
	}
}

bool show_trial_results(void) {
	trial_showing_result=true;
	retry_result=false;
	result_cursor=0;
	is_menu_shown=is_paused=1;
	clear_kbd_buf();
	draw_menu();
	menu_was_closed();
	trial_showing_result=false;
	trial_picker_requested=!retry_result;
	return retry_result;
}
