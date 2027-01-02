// SPDX-License-Identifier: GPL-3.0-or-later
// Small background paintings, in physical pixels on the room's ARGB copy.
// Keep light, masonry, contents and bars in one layer behind all tile art.
static Uint32 *cellar_at(int x,int y) {
	return (Uint32*)((byte*)dungeon_backdrop->pixels+y*dungeon_backdrop->pitch)+x;
}

static int cellar_grain(int x,int y) {
	return (int)(wall_block_hash(drawn_room,y,x)%15)-7;
}

static Uint32 cellar_rgb(int r,int g,int b) {
	return 0xff000000u | (MAX(0,MIN(255,r))<<16) | (MAX(0,MIN(255,g))<<8) | MAX(0,MIN(255,b));
}

// Shade the existing material, keeping its grain and hue. The room's
// torch pass adds light afterwards. All coordinates are backdrop pixels.
static Uint32 cellar_shade(Uint32 color,int amount) {
	int k=128-MIN(128,MAX(0,amount));
	return cellar_rgb(((color>>16)&255)*k/128,((color>>8)&255)*k/128,(color&255)*k/128);
}

// Short soft shadows where objects touch a floor, shelf or one another.
// Clip against the authored footprint (including the one row below base).
static void cellar_shadow(int cx,int base,int radius) {
	for (int x=-radius;x<=radius;x++) for (int y=-7;y<=1;y++) {
		int d=96*x*x/(radius*radius)+3*(y+1)*(y+1);
		if (d>=96) continue;
		Uint32 *p=cellar_at(cx+x,base+y);
		*p=cellar_shade(*p,(96-d)*(96-d)/96);
	}
}

// Foreshortened iron hoops, end grain and stave seams on a cask on its side.
static void cellar_cask(int cx,int cy,int light) {
	cellar_shadow(cx+2,cy+13,16);
	for (int z=6;z>=0;--z) for (int y=-13;y<=13;y++) for (int x=-13;x<=13;x++) {
		int r=x*x+y*y;
		if (r>169) continue;
		int grain=cellar_grain(cx+x+z,cy+y);
		int v=light+grain-2*y-x;
		Uint32 rgb;
		if (z || r>=109) {
			v=v/2+(r>=145 ? -16 : r>=128 ? 17 : -8);
			if (z && z<5) v-=18;
			rgb=cellar_rgb(v+9,v+4,v);
		} else {
			int seam=(x+16+(y+13)/5)%5;
			v+=seam==0 ? -31 : seam==1 ? 8 : 0;
			if (r>88) v-=21;
			rgb=cellar_rgb(v+14,v*7/10+5,v*2/5+4);
		}
		// Lower staves recede under the rim. Preserve its narrow glint.
		int occlusion=19+MAX(0,y+5)*2+(z ? 12 : 0);
		if (!z && r<109) occlusion+=MAX(0,r-64)/2;
		*cellar_at(cx+x+z,cy+y-z/2)=cellar_shade(rgb,occlusion);
	}
}

static void cellar_barrel(int cx,int base,int light) {
	cellar_shadow(cx,base,18);
	for (int y=-39;y<=0;y++) for (int x=-15;x<=15;x++) {
		int u=y+19, w=15-u*u/101;
		int lid=x*x+12*(y+35)*(y+35);
		if (lid>144 && (abs(x)>w || y< -35 || y> -x*x/54)) continue;
		int v=light+cellar_grain(cx+x,base+y)-x-abs(x+4)*3;
		int seam=(x*14/w+17)%5, hoop=y+39+x*x/53;
		Uint32 rgb;
		if (lid<112) {
			v+=((y+39)%3 ? 15 : -8);
			rgb=cellar_rgb(v+18,v*3/4+9,v/2);
		} else if (lid<=144 || hoop<9 || (hoop>=29 && hoop<=32) || hoop>=38) {
			v=v*3/5+((hoop==6 || hoop==29 || lid<=144) ? 31 : -4);
			rgb=cellar_rgb(v+7,v+4,v);
		} else {
			v+=seam==0 ? -26 : seam==1 ? 9 : 0;
			if (hoop==9 || hoop==33) v-=29;
			rgb=cellar_rgb(v+10,v*2/3,v/3);
		}
		int occlusion=19+MAX(0,y+16)*2+MAX(0,abs(x)-9)*3;
		if (lid<112) occlusion+=MAX(0,lid-58)/3;
		else if (hoop>=9 && hoop<13) occlusion+=(13-hoop)*6;
		else if (hoop>=33 && hoop<37) occlusion+=(37-hoop)*6;
		*cellar_at(cx+x,base+y)=cellar_shade(rgb,occlusion);
	}
}

static void cellar_jar(int cx,int base) {
	cellar_shadow(cx,base,11);
	for (int y=0;y<=23;y++) {
		int w=y<3 ? 5 : y<7 ? 3 : 9-(y-14)*(y-14)/12;
		for (int x=-w;x<=w;x++) {
			int v=82-abs(x+3)*6+cellar_grain(cx+x,base+y);
			if (!y || y==3 || y==10 || y==22) v-=42;
			if (y==1 || y==9 || y==12) v+=30;
			int shade=20+MAX(0,y-14)*5+(y>=3 && y<=6 ? 18 : 0);
			*cellar_at(cx+x,base-23+y)=cellar_shade(cellar_rgb(v+28,v*2/3+5,v/2+2),shade);
		}
	}
}

static void cellar_crate(int cx,int base) {
	cellar_shadow(cx,base,18);
	for (int y=0;y<=29;y++) for (int x=0;x<=33;x++) {
		int edge=MIN(MIN(y,29-y),MIN(x,33-x));
		int v=68+cellar_grain(cx+x,base+y)-y/2;
		int brace=MIN(edge,MIN(abs(x-y-2),abs(x+y-31)));
		int shade=22+MAX(0,y-20)*4;
		if (brace<3) v+=edge==0 ? -26 : 23;
		else {
			v+=x%6==0 ? -23 : x%6;
			shade+=MAX(0,7-brace)*7;
		}
		if (edge==1 && (x==1 || x==32) && (y==1 || y==28)) v=25;
		*cellar_at(cx+x-17,base-29+y)=cellar_shade(cellar_rgb(v+7,v*3/4,v*5/11),shade);
	}
}

// The recess is 156 x 88. Use a shallow segmented arch over the opening.
// The lamp and contents sit behind all ironwork, including the sill.
static void cellar_bay(int cx,int base,bool reverse) {
	int lamp=reverse ? 35 : -35;
	bool stacked=wall_block_hash(drawn_room,17,9)&1;
	for (int x=-78;x<=78;x++) {
		int arch=87-x*x/290;
		// Fade into the existing wall, above the arch.
		for (int y=arch+1;y<=MIN(arch+4,88);y++) {
			Uint32 *p=cellar_at(cx+x,base-y);
			*p=cellar_shade(*p,7*(arch+5-y));
		}
		for (int y=0;y<=arch;y++) {
			int d=MIN(78-abs(x),arch-y);
			int dx=x-lamp, dy=y-53;
			int glow=184*425/(425+dx*dx+dy*dy);
			int grain=cellar_grain(cx+x,base-y);
			Uint32 *p=cellar_at(cx+x,base-y);
			if (d<9) {
				int joint=(arch-y<9 ? x+84 : y+5)%21;
				int v=62+grain+cellar_grain((x+84)/21,y/21)+glow/5;
				v+=!joint || !d || d==8 ? -34 : joint==1 || d==1 ? 20 : 0;
				int shade=9+MAX(0,d-3)*8+MAX(0,12-y)*3;
				if (joint>=18) shade+=(joint-17)*7;
				*p=cellar_shade(cellar_rgb(v+4,v+1,v-4),shade);
			} else {
				int seam=(x+84+14*(y/13%2))%28;
				int v=40+grain+cellar_grain((x+84)/28,y/13);
				if (y<8) v-=13;
				else if (!seam || !(y%13)) v-=19;
				else if (y%13==12) v+=10;
				// Occlusion from the arch reveal, sill and ironwork.
				int shade=12+MAX(0,22-d)*4+MAX(0,13-y)*3;
				if ((x+70)%14<5 || (y+3)%29<6) shade+=15;
				*p=cellar_shade(cellar_rgb(v+glow,v*4/5+glow*3/5,v*3/4+glow/6),shade);
			}
		}
	}
	for (int y=0;y<20;y++) {
		int w=y<6 ? 1 : y<10 ? 4 : (21-y)/3;
		for (int x=-w;x<=w;x++) {
			int dx=y<10 ? x : x+(y-9)/4;
			*cellar_at(cx+lamp+dx,base-38-y)=y<10 ? (y==9 ? 0xffcc8130 : 0xff562d12) :
				cellar_rgb(255,219-abs(x)*28,137-abs(x)*54);
		}
	}
	int dir=reverse ? -1 : 1;
	if (stacked) {
		cellar_cask(cx+46*dir,base-18,78);
		cellar_cask(cx+18*dir,base-18,93);
		cellar_cask(cx+32*dir,base-43,107);
	} else {
		cellar_barrel(cx+47*dir,base-6,102);
		cellar_barrel(cx+14*dir,base-5,128);
	}
	cellar_cask(cx-17*dir,base-18,101);
	cellar_jar(cx-50*dir,base-6);
	for (int x=-69;x<=69;x++) for (int y=0;y<=78-x*x/290;y++) {
		int bar=(x+70)%14, rail=(y+3)%29;
		Uint32 *p=cellar_at(cx+x,base-y);
		int reveal=MIN(69-abs(x),78-x*x/290-y);
		int shade=16+MAX(0,12-reveal)*3+MAX(0,9-y)*3;
		if (bar>2 && rail>3 && y>3) {
			*p=cellar_shade(*p,shade);
			continue;
		}
		int v=29+cellar_grain(cx+x,base-y)/2;
		int shine=MAX(0,65-abs(x-lamp)/2-abs(y-53)/2);
		if (bar==1 && rail==2) v+=45;
		else if (rail==3 || bar==(x>lamp ? 0 : 2)) v+=13+shine;
		else if (bar==1 || rail==1) v-=13;
		*p=cellar_shade(cellar_rgb(v+shine/4,v,v*4/5+5),shade/2);
	}
}

enum cellar_item { BAY, STACK, STORES };
static void cellar_scenery(SDL_Rect cage) {
	// Authored positions on permanent floor runs. Never rescan for another
	// spot when a pickup disappears, a gate lifts or a loose slab falls.
	static const struct { int stage,room,row,x,kind; } sites[] = {
		{1,1,0,352,BAY}, {1,3,1,503,STACK}, {1,9,1,505,STORES},
		{1,15,0,536,BAY}, {1,17,0,431,BAY}, {1,21,0,500,STACK},
		{2,1,0,538,BAY}, {2,7,0,512,STORES}, {2,19,1,502,STACK},
		{2,20,1,317,STORES}, {2,24,2,222,BAY},
		{3,4,0,380,STACK}, {3,10,0,535,BAY}, {3,14,0,125,STORES},
		{7,2,0,250,BAY}, {7,7,0,190,STACK},
		{7,9,0,510,STORES}, {7,10,0,283,BAY}, {7,16,0,536,BAY}, {7,22,2,500,STACK},
		{8,1,0,158,BAY}, {8,5,1,446,BAY}, {8,7,0,510,STACK},
		{8,12,2,242,BAY}, {8,14,1,125,STORES}, {8,18,0,125,STACK},
		{8,19,1,470,BAY}, {8,22,0,380,STACK}, {8,24,0,507,BAY},
		{9,7,0,511,STORES}, {9,13,2,380,STACK}, {9,16,0,573,STORES},
		{9,17,1,210,BAY}, {9,22,0,476,BAY}, {12,23,1,531,STACK},
		{13,5,0,566,STORES}, {13,21,1,533,BAY},
		{13,23,1,332,BAY}, {13,24,2,259,STACK}
	};
	for (int i=0;i<COUNT(sites);i++) {
		if (current_level!=sites[i].stage || drawn_room!=sites[i].room) continue;
		int cx=sites[i].x, row=sites[i].row, base=row*126+93;
		int radius=sites[i].kind==BAY ? 78 : 52;
		SDL_Rect bounds={cx-radius,base-88,2*radius+1,90};
		if (SDL_HasIntersection(&bounds,&cage) || cx-radius<64 || cx+radius>=dungeon_backdrop->w ||
		    base+1>=dungeon_backdrop->h) return;
		// A torch belongs to the previous cell but projects 50 physical
		// pixels into this one. Reject altered maps and false walls too.
		int start=(cx-radius)/64, end=(cx+radius)/64;
		for (int c=start-1;c<=end;c++) {
			int pos=(drawn_room-1)*30+row*10+c;
			int tile=level.fg[pos]&31;
			if (c==start-1 && tile==tiles_19_torch && cx-radius>=start*64+50) continue;
			if (tile!=tiles_1_floor || visual_wall(drawn_room,c,row)) return;
		}
		if (sites[i].kind==BAY) {
			cellar_bay(cx,base,(drawn_room+current_level)&1);
		} else if (sites[i].kind==STACK) {
			cellar_shadow(cx,base,50);
			for (int j=0;j<3;j++) cellar_cask(cx-31+j*28,base-13,82-j*9);
			for (int j=0;j<2;j++) cellar_cask(cx-17+j*28,base-38,94-j*10);
		} else {
			cellar_crate(cx-29,base);
			cellar_jar(cx-31,base-30);
			cellar_barrel(cx+8,base,96);
			cellar_jar(cx+37,base);
		}
		return;
	}
}
