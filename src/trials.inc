// SPDX-License-Identifier: GPL-3.0-or-later
// Only the original levelset has medal targets. Times use 1/60 second units.
int trial_level;
Uint32 trial_ticks, trial_previous;
bool trial_saved=true, trial_picker_requested;
static struct {
	Uint32 version, best[TRIAL_LEVELS], checksum;
} trial_book;
static char trial_path[POP_MAX_PATH];

Uint32 trial_best(int level_no) {
	return trial_book.best[level_no-1];
}

Uint32 trial_target(int level_no,int rank) {
	// Initial targets in seconds, ordered gold, silver, bronze.
	static const unsigned seconds[TRIAL_LEVELS][3]={
		{55,80,120},{90,135,200},{95,140,210},{80,120,180},
		{85,130,200},{65,100,150},{95,145,215},{120,180,270},
		{130,195,290},{95,145,215},{100,150,225},{75,115,170},
		{45,70,110},{15,25,40}
	};
	return seconds[level_no-1][rank]*BASE_FPS;
}

int trial_medal(int level_no,Uint32 ticks) {
	if (ticks) for (int rank=0;rank<3;rank++)
		if (ticks<=trial_target(level_no,rank)) return rank;
	return 3;
}

static Uint32 trial_checksum(void) {
	Uint32 hash=2166136261u;
	for (int i=0;i<TRIAL_LEVELS;i++) hash=(hash^trial_book.best[i])*16777619u;
	return hash;
}

static bool trial_protected;
void trial_read(void) {
	if (trial_path[0]) return;
	char buffer[POP_MAX_PATH];
	SDL_strlcpy(trial_path,get_writable_file_path(buffer,sizeof(buffer),"PPR-TRIALS.DAT"),sizeof(trial_path));
	FILE *f=fopen(trial_path,"rb");
	if (f) {
		trial_protected=fread(&trial_book,sizeof(trial_book),1,f)!=1 || fgetc(f)!=EOF ||
		                ferror(f) || trial_book.version!=1 || trial_book.checksum!=trial_checksum();
		fclose(f);
	} else trial_protected=errno!=ENOENT;
	if (trial_protected) memset(&trial_book,0,sizeof(trial_book));
	trial_book.version=1;
	trial_saved=!trial_protected;
}

void trial_reset(void) {
	trial_ticks=0;
	trial_previous=trial_best(trial_level);
	// A fresh redraw delays exit_room for two ticks. The old level 6
	// falling-exit result must not count as a finish during that delay.
	roomleave_result=-1;
	checkpoint=seamless=is_restart_level=0;
	rem_min=custom->start_minutes_left;
	rem_tick=custom->start_ticks_left;
	hitp_beg_lev=custom->start_hitp;
	need_level1_music=0;
	text_time_total=text_time_remaining=is_show_time=0;
	resurrect_time=0;
	next_level=trial_level;
	map_reset();
}

void trial_complete(void) {
	if (!trial_level || !trial_ticks || (trial_previous && trial_ticks>=trial_previous)) return;
	trial_book.best[trial_level-1]=trial_ticks;
	trial_book.checksum=trial_checksum();
	trial_saved=!trial_protected && write_player_data(trial_path,&trial_book,sizeof(trial_book));
}
