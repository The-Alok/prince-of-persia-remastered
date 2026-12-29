// SPDX-License-Identifier: GPL-3.0-or-later
// Pause overlay uses 320x200 logical coordinates, previews use physical pixels.
#include <time.h>
static SaveSlot cards[AUTO_SLOT];

static void slot_labels(const SaveSlot *slot,char date[32],char played[40]) {
	SlotTiming t=slot_timing(slot);
	time_t when=(time_t)t.saved_at;
	struct tm *local=when>0?localtime(&when):NULL;
	if (!local || !strftime(date,32,"%Y-%m-%d   %H:%M",local))
		SDL_strlcpy(date,"Date unavailable",32);
	if (slot->version<3) {
		SDL_strlcpy(played,"Playtime unavailable",40);
		return;
	}
	uint64_t seconds=t.played_ticks/BASE_FPS;
	snprintf(played,40,"Played  %02llu:%02u:%02u",(unsigned long long)(seconds/3600),
	         (unsigned)(seconds/60%60),(unsigned)(seconds%60));
}
static int card_status[AUTO_SLOT], selected_card, confirm_card;
static bool saving_game;

static void open_slots(bool save) {
	saving_game = save;
	confirm_card = -1;
	selected_card = 0;
	uint32_t newest = 0;
	int empty = -1;
	for (int i = 0; i < (save ? SLOT_COUNT : AUTO_SLOT); i++) {
		card_status[i] = manual_slot_read(i + 1, &cards[i]);
		if (!card_status[i] && empty < 0) empty = i;
		if (card_status[i] == 1 && cards[i].sequence > newest) {
			newest = cards[i].sequence;
			selected_card = i;
		}
	}
	if (save && empty >= 0) selected_card = empty;
	drawn_menu = 2;
}

static void draw_slots(void) {
	paint(0,0,640,400,NAVY);
	caption(320,23,UI_TITLE,IVORY,saving_game?"Save game":"Load game",true);
	if (back_link()) {
		if (confirm_card>=0) confirm_card=-1;
		else drawn_menu=0;
		return;
	}
	int previous = selected_card;
	bool has_auto = !saving_game && card_status[SLOT_COUNT] == 1;
	int rows = has_auto ? 4 : 3;
	if (menu_control_x && selected_card < SLOT_COUNT) selected_card ^= 1;
	int row = (selected_card / 2 + rows + menu_control_y % rows) % rows;
	selected_card = MIN(SLOT_COUNT, row * 2 + selected_card % 2);
	int clicked = -1;
	for (int i = 0; i < SLOT_COUNT; ++i) {
		int x=12+(i%2)*312,y=46+(i/2)*96;
		rect_type box={y/2,x/2,(y+92)/2,(x+304)/2};
		if (have_mouse_input && is_mouse_over_rect(&box)) {
			selected_card=i;
			if (mouse_clicked) clicked=i;
		}
		paint(x,y,304,92,PANEL);
		SaveSlot *s=&cards[i];
		char label[96];
		int cx=x+220;
		if (card_status[i]==1) {
			SDL_Surface *image=SDL_CreateRGBSurfaceWithFormatFrom(s->preview,
				SLOT_W,SLOT_H,24,SLOT_W*3,SDL_PIXELFORMAT_RGB24);
			if (image) {
				SDL_Rect dest={x+8,y+6,SLOT_W,SLOT_H};
				SDL_BlitSurface(image,NULL,overlay_surface,&dest);
				SDL_FreeSurface(image);
			}
			char date[32],played[40];
			slot_labels(s,date,played);
			snprintf(label,sizeof(label),"Slot %02d   /   Level %02u",i+1,s->level_no);
			caption(cx,y+14,UI_BOLD,GOLD,label,true);
			snprintf(label,sizeof(label),"HP %u/%u    %02u:%02u",s->health,s->capacity,s->seconds/60,s->seconds%60);
			caption(cx,y+35,UI_SMALL,MUTED,label,true);
			caption(cx,y+55,UI_SMALL,IVORY,date,true);
			caption(cx,y+75,UI_SMALL,MUTED,played,true);
		} else {
			snprintf(label,sizeof(label),"Slot %02d",i+1);
			caption(x+152,y+30,UI_BOLD,GOLD,label,true);
			caption(x+152,y+58,UI_BODY,MUTED,card_status[i]?"Unreadable":"Empty",true);
		}
	}
	if (has_auto) {
		SaveSlot *s=&cards[SLOT_COUNT];
		rect_type bar={167,6,183,314};
		if (have_mouse_input && is_mouse_over_rect(&bar)) {
			selected_card=SLOT_COUNT;
			if (mouse_clicked) clicked=selected_card;
		}
		char label[96],date[32],played[40];
		slot_labels(s,date,played);
		snprintf(label,sizeof(label),"Autosave   /   Level %02u   /   %s",s->level_no,mode_names[s->mode]);
		paint(12,334,616,32,PANEL);
		caption(26,350,UI_BOLD,GOLD,label,false);
		caption(358,350,UI_SMALL,IVORY,date,true);
		caption(535,350,UI_SMALL,MUTED,played,true);
	}
	if (previous != selected_card) confirm_card = -1;
	bool automatic=selected_card==SLOT_COUNT;
	int x=12+selected_card%2*312,y=46+selected_card/2*96;
	int w=automatic?616:304,h=automatic?32:92;
	paint(x,y,w,2,GOLD);
	paint(x,y+h-2,w,2,GOLD);
	paint(x,y,2,h,GOLD);
	paint(x+w-2,y,2,h,GOLD);
	const char* blocked = NULL;
#ifdef USE_REPLAY
	if (replaying || recording) blocked = "Unavailable during replays";
#endif
	if (saving_game && (Kid.alive >= 0 || (is_feather_fall && !fixes->fix_quicksave_during_feather)))
		blocked = "Cannot save right now";
	if (!saving_game && card_status[selected_card] != 1)
		blocked = card_status[selected_card] ? "Cannot read this save" : "Empty slot";
	if (!blocked && (pressed_enter || clicked == selected_card)) {
		if (saving_game && card_status[selected_card] && confirm_card != selected_card)
			confirm_card = selected_card;
		else {
			pending_slot = (selected_card + 1) * (saving_game ? 1 : -1);
			need_close_menu = true;
		}
	}
	const char* help = blocked ? blocked : confirm_card >= 0 ?
		"Select again to overwrite" : "Select a slot";
	if (!saving_game && !blocked && card_status[selected_card]==1)
		help=mode_names[cards[selected_card].mode];
	caption(320,383,UI_SMALL,confirm_card>=0?GOLD:MUTED,help,true);
}
