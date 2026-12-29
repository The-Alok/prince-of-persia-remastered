// SPDX-License-Identifier: GPL-3.0-or-later
// Lifetime counters belong to the player, outside quick_process and rewind.
static PlayerStats totals;
static char stats_path[POP_MAX_PATH];
static bool stats_dirty, stats_protected;
static int attempt_level;
static Uint32 attempt_ticks, unsaved_ticks;
static bool full_attempt;

static bool stats_playing(void);
Uint32 badge_progress[BADGE_COUNT];
#include "achievements.inc"

static Uint32 stats_checksum(const PlayerStats *s) {
	const byte *data=(const byte*)s;
	Uint32 hash=2166136261u;
	for (size_t i=0;i<offsetof(PlayerStats,checksum);i++)
		hash=(hash^data[i])*16777619u;
	return hash;
}

static bool write_player_data(const char *path,const void *data,size_t size) {
	char temp[POP_MAX_PATH+8];
	snprintf(temp,sizeof(temp),"%s.tmp",path);
	FILE *f=fopen(temp,"wb");
	if (!f) return false;
	bool ok=fwrite(data,size,1,f)==1;
	if (fclose(f)) ok=false;
#ifdef _WIN32
	if (ok) ok=MoveFileExA(temp,path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
#else
	if (ok) ok=rename(temp,path)==0;
#endif
	if (!ok) remove(temp);
	return ok;
}

bool stats_flush(void) {
	if (stats_protected) return false;
	if (!stats_dirty) return true;
	unsaved_ticks=0;
	totals.checksum=stats_checksum(&totals);
	bool ok=write_player_data(stats_path,&totals,sizeof(totals));
	stats_dirty=!ok;
	return ok;
}

static void stats_exit(void) {
	stats_flush();
}

const PlayerStats *stats_read(void) {
	char buffer[POP_MAX_PATH];
	const char *path=get_writable_file_path(buffer,sizeof(buffer),"PPR-STATS.DAT");
	if (!strcmp(stats_path,path)) return &totals;
	if (!stats_path[0]) atexit(stats_exit);
	else stats_flush();
	SDL_strlcpy(stats_path,path,sizeof(stats_path));
	totals=(PlayerStats){.version=1};
	stats_dirty=stats_protected=false;
	unsaved_ticks=0;
	FILE *f=fopen(path,"rb");
	if (!f) {
		stats_protected=errno!=ENOENT;
		update_badges(false);
		return &totals;
	}
	PlayerStats saved;
	if (fread(&saved,sizeof(saved),1,f)==1 && fgetc(f)==EOF && !ferror(f) &&
	    saved.version==1 && saved.checksum==stats_checksum(&saved))
		totals=saved;
	else stats_protected=true; // Never overwrite an unknown or damaged profile.
	fclose(f);
	update_badges(false);
	return &totals;
}

static bool stats_allowed(void) {
	return !trial_level && current_level>=1 && current_level<=STATS_LEVELS && start_level>=0 &&
	       !demo_mode && !replaying && !recording && !cheats_enabled &&
	       !is_cutscene && !is_ending_sequence && !is_paused;
}

static bool stats_playing(void) {
	return attempt_level==current_level && stats_allowed();
}

static void count_stat(Uint32 *value) {
	if (*value<UINT32_MAX) ++*value;
	stats_dirty=true;
}

void stats_interrupt(void) {
	full_attempt=false;
}

void stats_begin(bool partial) {
	attempt_level=0;
	attempt_ticks=0;
	if (!stats_allowed()) return;
	stats_read();
	attempt_level=current_level;
	full_attempt=!partial;
	stats_visit();
}

void stats_visit(void) {
	if (!stats_playing() || Kid.room<1 || Kid.room>ROOMCOUNT) return;
	Uint32 *seen=&totals.rooms[current_level-1];
	Uint32 bit=1u<<(Kid.room-1);
	if (!(*seen&bit)) {
		*seen|=bit;
		stats_dirty=true;
		update_badges(true);
	}
}

void stats_tick(int duration) {
	// Custom games may use cheats and still track time in their own slots.
	if (duration>0 && hitp_curr>0 && start_level>=0 && current_level>=1 && current_level<=STATS_LEVELS &&
	    next_level==current_level && !trial_level && !demo_mode && !replaying && !recording &&
	    !is_cutscene && !is_ending_sequence && !is_paused && campaign_ticks<=UINT64_MAX-duration)
		campaign_ticks+=duration;
	if (!stats_allowed()) {
		if (recording || replaying || cheats_enabled) stats_interrupt();
		return;
	}
	if (next_level!=current_level) return;
	// Mid-game restores can change level without passing through play_level.
	if (attempt_level!=current_level) stats_begin(true);
	if (hitp_curr<=0 || duration<=0) return;
	stats_visit();
	advance_badges(duration);
	if (UINT32_MAX-totals.ticks>=(Uint32)duration) totals.ticks+=duration;
	if (UINT32_MAX-attempt_ticks>=(Uint32)duration) attempt_ticks+=duration;
	stats_dirty=true;
	unsaved_ticks+=duration;
	if (unsaved_ticks>=30*BASE_FPS) stats_flush();
}

void stats_finish(void) {
	if (!stats_playing() || !attempt_ticks) return;
	stats_visit();
	count_stat(&totals.clears);
	Uint32 *best=&totals.best[current_level-1];
	if (full_attempt && (!*best || attempt_ticks<*best)) *best=attempt_ticks;
	attempt_level=0;
	update_badges(true);
	stats_flush();
}

void stats_potion(void) {
	if (!stats_playing()) return;
	count_stat(&totals.potions);
	update_badges(true);
}

void stats_enemy(void) {
	if (stats_playing() && Guard.alive<0 && Guard.charid!=charid_1_shadow &&
	    Guard.charid!=charid_24_mouse) {
		count_stat(&totals.enemies);
		update_badges(true);
	}
}
