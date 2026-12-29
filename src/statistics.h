// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef PPR_STATISTICS_H
#define PPR_STATISTICS_H

enum { STATS_LEVELS=14 };
typedef struct {
	Uint32 version, ticks, deaths, enemies, potions, clears;
	Uint32 rooms[STATS_LEVELS], best[STATS_LEVELS];
	Uint32 checksum;
} PlayerStats;

const PlayerStats *stats_read(void);
bool stats_flush(void);
void stats_begin(bool partial);
void stats_interrupt(void);
void stats_tick(int duration);
void stats_visit(void);
void stats_finish(void);
void stats_potion(void);
void stats_enemy(void);
enum { BADGE_COUNT=12, FIRST_SECRET=9 };
typedef struct {
	const char *name, *description;
	Uint32 goal;
} Achievement;
extern const Achievement achievements[BADGE_COUNT];
extern Uint32 badge_progress[BADGE_COUNT];
int rooms_seen(Uint32 bits);
int achievement_notice(void);
void draw_achievement_notice(int id);
#endif
