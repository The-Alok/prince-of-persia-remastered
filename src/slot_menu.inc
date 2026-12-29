// SPDX-License-Identifier: GPL-3.0-or-later
// Pause overlay uses 320x200 logical coordinates, previews use physical pixels.
static SaveSlot cards[AUTO_SLOT];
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
	draw_rect_with_alpha(&screen_rect, color_0_black, 220);
	rect_type title = {5, 0, 17, 320}, hint = {181, 0, 199, 320};
	show_text_with_color(&title, halign_center, valign_top,
		saving_game ? "SAVE GAME" : "LOAD GAME", color_15_brightwhite);
	int previous = selected_card;
	bool has_auto = !saving_game && card_status[SLOT_COUNT] == 1;
	int rows = has_auto ? 4 : 3;
	if (menu_control_x && selected_card < SLOT_COUNT) selected_card ^= 1;
	int row = (selected_card / 2 + rows + menu_control_y % rows) % rows;
	selected_card = MIN(SLOT_COUNT, row * 2 + selected_card % 2);
	int clicked = -1;
	for (int i = 0; i < SLOT_COUNT; ++i) {
		int x = 6 + (i % 2) * 156, y = 19 + (i / 2) * 53;
		rect_type box = {y, x, y + 48, x + 151};
		if (have_mouse_input && is_mouse_over_rect(&box)) {
			selected_card = i;
			if (mouse_clicked) clicked = i;
		}
		SDL_Rect area = {2*x, 2*y, 302, 96};
		SDL_FillRect(overlay_surface, &area, SDL_MapRGBA(overlay_surface->format, 19, 29, 48, 255));
		SaveSlot* s = &cards[i];
		char label[96];
		rect_type info = {y+6, x+3, y+44, x+148};
		if (card_status[i] == 1) {
			SDL_Surface* image = SDL_CreateRGBSurfaceWithFormatFrom(s->preview,
				SLOT_W, SLOT_H, 24, SLOT_W * 3, SDL_PIXELFORMAT_RGB24);
			if (image) {
				SDL_Rect dest = {2*x+8, 2*y+8, SLOT_W, SLOT_H};
				SDL_BlitSurface(image, NULL, overlay_surface, &dest);
				SDL_FreeSurface(image);
			}
			info.left = x+70;
			snprintf(label, sizeof(label), "SLOT %d\nLEVEL %u\nHP %u/%u\n%02u:%02u",
				i+1, s->level_no, s->health, s->capacity, s->seconds/60, s->seconds%60);
		} else {
			snprintf(label, sizeof(label), "SLOT %d\n%s", i+1, card_status[i] ? "UNREADABLE" : "EMPTY");
		}
		show_text_with_color(&info, halign_center, valign_middle, label, color_15_brightwhite);
	}
	if (has_auto) {
		SaveSlot* s = &cards[SLOT_COUNT];
		rect_type bar = {175,6,196,313};
		if (have_mouse_input && is_mouse_over_rect(&bar)) {
			selected_card = SLOT_COUNT;
			if (mouse_clicked) clicked = selected_card;
		}
		char label[96];
		snprintf(label,sizeof(label),"AUTOSAVE   /   LEVEL %u   /   %s",s->level_no,mode_names[s->mode]);
		draw_rect_with_alpha(&bar,color_0_black,220);
		show_text_with_color(&bar,halign_center,valign_middle,label,color_15_brightwhite);
		if (selected_card == SLOT_COUNT) draw_rect_contours(&bar,color_14_brightyellow);
	}
	if (previous != selected_card) confirm_card = -1;
	int x = 6 + selected_card%2*156, y = 19 + selected_card/2*53;
	rect_type focus = {y, x, y+48, x+151};
	if (selected_card < SLOT_COUNT) draw_rect_contours(&focus, color_14_brightyellow);
	const char* blocked = NULL;
#ifdef USE_REPLAY
	if (replaying || recording) blocked = "UNAVAILABLE DURING REPLAYS";
#endif
	if (saving_game && (Kid.alive >= 0 || (is_feather_fall && !fixes->fix_quicksave_during_feather)))
		blocked = "CANNOT SAVE RIGHT NOW";
	if (!saving_game && card_status[selected_card] != 1)
		blocked = card_status[selected_card] ? "CANNOT READ THIS SAVE" : "EMPTY SLOT";
	if (!blocked && (pressed_enter || clicked == selected_card)) {
		if (saving_game && card_status[selected_card] && confirm_card != selected_card)
			confirm_card = selected_card;
		else {
			pending_slot = (selected_card + 1) * (saving_game ? 1 : -1);
			need_close_menu = true;
		}
	}
	const char* help = blocked ? blocked : confirm_card >= 0 ?
		"SELECT AGAIN TO OVERWRITE" : "SELECT A SLOT";
	if (!saving_game && !blocked && card_status[selected_card]==1)
		help=mode_names[cards[selected_card].mode];
	if (has_auto && selected_card < SLOT_COUNT && card_status[selected_card]==1 && !blocked)
		show_text_with_color(&title, halign_right, valign_top, help, color_7_lightgray);
	if (!has_auto) show_text_with_color(&hint, halign_center, valign_top, help, color_15_brightwhite);
}
