// SPDX-License-Identifier: GPL-3.0-or-later
// All criteria are monotonic. Existing statistics already encode earned
// badges, so this adds no bytes to profiles, saves or rewind history.
const Achievement achievements[BADGE_COUNT]={
	{"First sip","Collect a potion.",1},
	{"First victory","Defeat an enemy.",1},
	{"Pathfinder","Explore 10 different rooms.",10},
	{"Up the stairs","Clear a level.",1},
	{"Apothecary","Collect 10 potions.",10},
	{"Sword master","Defeat 10 enemies.",10},
	{"Cartographer","Explore 50 different rooms.",50},
	{"Steady hand","Set a best time on 5 different levels.",5},
	{"Palace veteran","Clear 20 levels across all attempts.",20},
	{"Every corner","Explore 12 rooms in a single level.",12},
	{"Fleet feet","Set a time under 90 seconds on any of levels 1 to 13.",1},
	{"Royal seal","Set a best time on all 14 levels.",14}
};

static Uint32 earned, pending_badges;
static int notice_id=-1, notice_ticks;

int rooms_seen(Uint32 bits) {
	int n=0;
	for (;bits;bits&=bits-1) ++n;
	return n;
}

static void update_badges(bool announce) {
	unsigned rooms=0,most=0,levels=0,fast=0;
	for (int i=0;i<STATS_LEVELS;i++) {
		unsigned n=rooms_seen(totals.rooms[i]);
		rooms+=n;
		most=MAX(most,n);
		if (totals.best[i]) {
			levels++;
			if (i<13 && totals.best[i]<90*BASE_FPS) fast=1;
		}
	}
	Uint32 values[BADGE_COUNT]={totals.potions,totals.enemies,rooms,totals.clears,
		totals.potions,totals.enemies,rooms,levels,totals.clears,most,fast,levels};
	Uint32 mask=0;
	for (int i=0;i<BADGE_COUNT;i++) {
		badge_progress[i]=MIN(values[i],achievements[i].goal);
		if (badge_progress[i]==achievements[i].goal) mask|=1u<<i;
	}
	Uint32 added=mask&~earned;
	earned=mask;
	if (!announce) {
		pending_badges=0;
		notice_id=-1;
	} else if (added) {
		if (achievement_alerts) pending_badges|=added;
		stats_flush();
	}
}

static void advance_badges(int duration) {
	if (!achievement_alerts) {
		pending_badges=0;
		notice_id=-1;
		return;
	}
	if (notice_id>=0 && (notice_ticks-=duration)<=0) notice_id=-1;
	if (notice_id<0 && pending_badges) {
		for (int i=0;i<BADGE_COUNT;i++) if (pending_badges&(1u<<i)) {
			pending_badges&=~(1u<<i);
			notice_id=i;
			notice_ticks=BASE_FPS*5/2;
			break;
		}
	}
}

int achievement_notice(void) {
	return achievement_alerts && stats_playing() && hitp_curr>0 && !is_global_fading &&
	       !is_blind_mode && next_level==current_level ? notice_id : -1;
}
