// SPDX-License-Identifier: GPL-3.0-or-later
// Twelve physical pixels per row at unit scale. G = gold, W = ivory,
// C = enamel. Locked badges show silhouettes. Hidden ones share a lock.
static const char badge_art[][12][13]={
	{"....GGGG....",".....WW.....",".....WW.....","....W..W....","...W....W...","..W......W..",".W..CCCCCCW.",".W.CWCCCCCW.",".W.CWCCCCCW.","..W.CCCCCW..","...WWWWWW...","....GGGG...."},
	{".....GG.....","..GGGWWGGG..",".GWWWWWWWWG.",".GCCCWWCCCG.",".GCCCWWCCCG.",".GWWWWWWWWG.",".GCCCWWCCCG.","..GCCWWCCG..","..GCCWWCCG..","...GCWWCG...","....GWWG....",".....GG....."},
	{".....W......","....GWGG....","..GG.W..GG..",".G...W....G.",".G..WWC...G.",".G.WWWCCCCG.","WGGCCCWWWGGW",".G...CWW..G.",".G....C...G.","..GG..C.GG..","....GGCG....","......C....."},
	{".........GG.","........GCCG","........GCCG","........GCCG","........GCCG","......WWWWWW","......CCCCCC","....WWWWWWWW","....CCCCCCCC","..WWWWWWWWWW","..CCCCCCCCCC","WWWWWWWWWWWW"},
	{"....G..G....","..G.WGGW.G..","..W.W..W.W..","..W.W..W.W..","..W.W..W.W..","..W.G..G.W..",".W.W....W.W.","W.C.W..W.C.W","WCWCW..WCWCW","WCCCW..WCCCW",".WWW....WWW.","..G......G.."},
	{"W..........W","WW........WW",".WC......CW.","..WC....CW..","...WC..CW...","....WCCW....",".....WW.....","..G.CWWC.G..","...G....G...","..G.G..G.G..",".G........G.","G..........G"},
	{"..GG....GG..",".GWWGGGGWWG.","GWWWGCCGWWWG","GWCCGCCGWWWG","GWCWGCCGWCWG","GWWCGCCGCWWG","GWWWGCCGWWWG","GWWWGCCGWCWG","GWWWGCCGWWWG","GWWWGGGGWWWG",".GGG....GGG.","............"},
	{".....WW.....","...W.GG.W...",".W.G.GG.G.W.",".G.GGGGGG.G.",".GGCCWWCCGG.","..GCCWWCCG..","..GGGGGGGG..","...W....W...","....W..W....",".....WW.....","....GCCG....","...GGGGGG..."},
	{"..GGGGGGGG..","GGWCCCCCCWGG","G.WCWCCCCW.G","G.WCWCCCCW.G",".GGCCCCCCGG.","..GWCCCCWG..","...GWWWWG...","....GGGG....",".....GG.....",".....GG.....","...WWWWWW...","..GGGGGGGG.."},
	{".....GG.....","....GWWG....","...GWWWWG...","..GWGCCGWG..",".GWGCCCCGWG.","GWGCCWWCCGWG","GWGCCWWCCGWG",".GWGCCCCGWG.","..GWGCCGWG..","...GWWWWG...","....GWWG....",".....GG....."},
	{"..GGGGGGGG..","...W....W...","...WCCCCW...","...GWCCWG...","....GWWG....",".....GG.....",".....CC.....","....W..W....","...W.CC.W...","...WCCCCW...","..GGGGGGGG..",".WWWWWWWWWW."},
	{".....WW.....","..W..GG..W..","..GGGCCGGG..","WGGCCCCCCGGW",".GCCCWWCCCG.",".GCCWGGWCCG.",".GCCWGGWCCG.",".GCCCWWCCCG.","WGGCCCCCCGGW","..GGGCCGGG..","..W..GG..W..",".....WW....."},
	{"....WWWW....","...W....W...","..W......W..","..W......W..","..W......W..",".GGGGGGGGGG.",".GGGGWWGGGG.",".GGGW..WGGG.",".GGGG..GGGG.",".GGGGWWGGGG.",".GGGGGGGGGG.","..GGGGGGGG.."}
};

static bool earned_badge(int i) {
	return badge_progress[i]>=achievements[i].goal;
}

static void badge_icon(int id,int x,int y,int scale) {
	static const unsigned colors[]={0xd95a6f,0x5db7c5,0x75c8ba,0x699cd7,0xb881df,0xe3805c,
		0x68c397,0xbb7fcc,0xe78c51,0x62d1d9,0x95b8ec,0xe86183};
	bool unlocked=earned_badge(id);
	int art=!unlocked && id>=FIRST_SECRET ? BADGE_COUNT : id;
	for (int row=0;row<12;row++) for (int col=0;col<12;col++) {
		char pixel=badge_art[art][row][col];
		if (pixel=='.') continue;
		int color=pixel=='W'?IVORY:pixel=='G'?GOLD:colors[id];
		if (!unlocked) color=pixel=='C'?RULE:0x60748e;
		paint(x+col*scale,y+row*scale,scale,scale,color);
	}
}

void draw_achievement_notice(int id) {
	// Place the notice opposite the player. Blit only its 640x400 physical
	// subrectangle, never the rest of the menu surface or the original frame.
	int ax=2*calc_screen_x_coord(2*Kid.x-116);
	int x=ax<320?388:12;
	SDL_Rect notice={x,10,240,54};
	// The fallback bitmap font draws through the engine's current target.
	surface_type *previous=current_target_surface;
	current_target_surface=overlay_surface;
	paint(x,10,240,54,NAVY);
	paint(x,10,3,54,GOLD);
	paint(x+9,16,42,42,PANEL);
	badge_icon(id,x+12,19,3);
	caption(x+60,25,UI_SMALL,GOLD,"Achievement unlocked",false);
	caption(x+60,45,UI_BOLD,IVORY,achievements[id].name,false);
	current_target_surface=previous;
	SDL_BlitSurface(overlay_surface,&notice,merged_surface,&notice);
}

static int badge_cursor;
static void draw_badges(void) {
	int count=0;
	for (int i=0;i<BADGE_COUNT;i++) {
		if (earned_badge(i)) count++;
		int x=32+(i%6)*97,y=104+(i/6)*72;
		rect_type hit={y/2,x/2,(y+68)/2,(x+92)/2};
		if (have_mouse_input && is_mouse_over_rect(&hit)) badge_cursor=i;
	}
	for (int i=0;i<BADGE_COUNT;i++) {
		int x=32+(i%6)*97,y=104+(i/6)*72;
		bool focus=i==badge_cursor;
		paint(x,y,92,68,focus?GOLD:RULE);
		paint(x+1,y+1,90,66,focus?0x303044:PANEL);
		badge_icon(i,x+22,y+10,4);
		if (earned_badge(i)) diamond(x+82,y+10,3,GOLD);
	}
	const Achievement *a=&achievements[badge_cursor];
	bool done=earned_badge(badge_cursor),hidden=!done && badge_cursor>=FIRST_SECRET;
	char buf[64];
	snprintf(buf,sizeof(buf),"%d / %d earned",count,BADGE_COUNT);
	caption(550,28,UI_SMALL,GOLD,buf,true);
	caption(320,268,UI_BODY,done?GOLD:IVORY,hidden?"Hidden challenge":a->name,true);
	caption(320,295,UI_SMALL,MUTED,hidden?"Unlock this badge to reveal the challenge.":a->description,true);
	if (done) caption(320,328,UI_BOLD,GOLD,"Unlocked",true);
	else if (hidden) caption(320,328,UI_BOLD,MUTED,"Locked",true);
	else {
		paint(156,324,254,6,RULE);
		paint(156,324,254*badge_progress[badge_cursor]/a->goal,6,GOLD);
		snprintf(buf,sizeof(buf),"%u / %u",badge_progress[badge_cursor],a->goal);
		caption(456,327,UI_SMALL,IVORY,buf,true);
	}
}
