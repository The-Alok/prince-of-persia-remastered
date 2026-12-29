// SPDX-License-Identifier: GPL-3.0-or-later
// Included by seg000.c beside the legacy save serializer.
int pending_slot;
static SaveSlot slot_data;
static size_t slot_pos;

static const char* manual_path(int index, char* buffer) {
	static char name[32];
	snprintf(name, sizeof(name), SLOT_NAME, index);
	return get_writable_file_path(buffer, POP_MAX_PATH, name);
}

int manual_slot_read(int index, SaveSlot* s) {
	char path[POP_MAX_PATH];
	return slot_read(manual_path(index, path), s);
}

static int count_field(void* data, size_t size) {
	(void)data;
	slot_pos += size;
	return slot_pos <= sizeof(slot_data.state);
}

static int store_field(void* data, size_t size) {
	if (!count_field(data, size)) return 0;
	memcpy(slot_data.state + slot_pos - size, data, size);
	return 1;
}

static int restore_field(void* data, size_t size) {
	memcpy(data, slot_data.state + slot_pos, size);
	slot_pos += size;
	return 1;
}

static int save_manual(int index) {
	if (Kid.alive >= 0 || (is_feather_fall && !fixes->fix_quicksave_during_feather)) return 0;
	uint32_t newest = 0;
	for (int i = 1; i <= AUTO_SLOT; ++i)
		if (manual_slot_read(i, &slot_data) == 1 && slot_data.sequence > newest)
			newest = slot_data.sequence;
	memset(&slot_data, 0, sizeof(slot_data));
	slot_data.version = 3;
	slot_data.mode = active_mode;
	slot_data.sequence = newest + 1;
	slot_data.level_no = current_level;
	slot_data.health = hitp_curr;
	slot_data.capacity = hitp_max;
	slot_data.seconds = rem_min < 0 ? -(rem_min+1)*60 + (719-rem_tick)/12 : MAX(0, (rem_min - 1) * 60 + (rem_tick + 11) / 12);
	slot_pos = 0;
	if (!quick_process(store_field)) return 0;
	slot_data.length = slot_pos;
	if (slot_pos+sizeof(explored)>SLOT_TIMING_OFFSET) return 0;
	if (map_available()) memcpy(slot_data.state+slot_pos,&explored,sizeof(explored));
	time_t now=time(NULL);
	SlotTiming timing={now>0?(uint64_t)now:0,campaign_ticks};
	memcpy(slot_data.state+SLOT_TIMING_OFFSET,&timing,sizeof(timing));

	// Take only the game scene, excluding the pause overlay and footer.
	SDL_Surface* thumb = SDL_CreateRGBSurfaceWithFormatFrom(slot_data.preview,
		SLOT_W, SLOT_H, 24, SLOT_W * 3, SDL_PIXELFORMAT_RGB24);
	if (!thumb) return 0;
	SDL_Rect scene = {0, 0, onscreen_surface_->w, 192 * get_render_scale()};
	int ok = SDL_BlitScaled(onscreen_surface_, &scene, thumb, NULL) == 0;
	SDL_FreeSurface(thumb);
	if (!ok) return 0;
	slot_data.checksum = slot_checksum(&slot_data);
	char buffer[POP_MAX_PATH], temp[POP_MAX_PATH + 8];
	const char* path = manual_path(index, buffer);
	snprintf(temp, sizeof(temp), "%s.tmp", path);
	FILE* f = fopen(temp, "wb");
	if (!f) return 0;
	ok = fwrite(&slot_data, sizeof(slot_data), 1, f) == 1;
	if (fclose(f)) ok = 0;
#ifdef _WIN32
	if (ok) ok = MoveFileExA(temp, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
#else
	if (ok) ok = rename(temp, path) == 0;
#endif
	if (!ok) remove(temp);
	return ok;
}

void save_level_entry(void) {
	if (trial_level || (active_mode != MODE_REMASTERED && active_mode != MODE_ADVENTURE) ||
	    recording || replaying || pending_slot || need_quick_load || current_level < 1 ||
	    current_level > 14 || is_restart_level) return;
	if (!save_manual(AUTO_SLOT)) {
		display_text_bottom("AUTOSAVE FAILED");
		text_time_total = text_time_remaining = 24;
	}
}

static int load_manual(int index) {
	// Validate the complete record and layout before mutating any game state.
	slot_pos = 0;
	if (manual_slot_read(index, &slot_data) != 1 ||
	    !quick_process(count_field) || slot_pos != slot_data.length ||
	    (slot_data.version==3 && slot_pos+sizeof(explored)>SLOT_TIMING_OFFSET)) return 0;
	stop_sounds();
	select_mode(slot_data.mode);
	slot_pos = 0;
	quick_process(restore_field);
	campaign_ticks=slot_timing(&slot_data).played_ticks;
	map_restore(slot_data.version>=2 && sizeof(slot_data.state)-slot_pos>=sizeof(explored)
	            ? slot_data.state+slot_pos : NULL);
	restore_room_after_quick_load();
	update_screen();
	return 1;
}

static void perform_manual_op(void) {
	int index = pending_slot;
	pending_slot = 0;
	int allowed = index >= -AUTO_SLOT && index <= SLOT_COUNT;
#ifdef USE_REPLAY
	allowed = allowed && !recording && !replaying;
#endif
	if (index > 0)
		display_text_bottom(allowed && save_manual(index) ? "GAME SAVED" : "SAVE FAILED");
	else
		display_text_bottom(allowed && load_manual(-index) ? "GAME LOADED" : "LOAD FAILED");
	text_time_total = text_time_remaining = 24;
}
