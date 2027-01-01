// SPDX-License-Identifier: GPL-3.0-or-later
// A visual clock only. Presenting a menu, taking a screenshot or redrawing
// a room must never spawn particles or consume gameplay random numbers.
#include <math.h>
static Uint32 particle_frame;

void advance_room_particles(void) {
	if ((dust_and_embers || drips_and_sunbeams || ambience_volume) && !is_paused && !is_cutscene) particle_frame++;
}

static bool near_actor(const char_type *actor,int x,int y) {
	if (actor->room!=drawn_room || actor->direction==dir_56_none) return false;
	// Convert the actor's X280 anchor to logical X320, then physical pixels.
	int ax=2*calc_screen_x_coord(2*actor->x-116);
	int ay=2*actor->y;
	return abs(x-ax)<39 && y>ay-110 && y<ay+12;
}

// A small soft footprint distributes subpixel motion across neighboring
// physical pixels. Flip after clipping so even the edge pixels mirror exactly.
static void mote(SDL_Surface *dst,float x,float y,int strength,bool ember,bool gold) {
	if (strength<=0 || x<0 || x>=LIGHT_W-2 || y<0 || y>=LIGHT_H-2) return;
	int ix=(int)x,iy=(int)y;
	if (near_actor(&Kid,ix,iy) || near_actor(&Guard,ix,iy)) return;
	int row=MIN(2,iy/126),col=ix/64;
	int shape=light_shape(drawn_room,col,row);
	if (shape==MASONRY || (shape!=OPEN_SPACE && iy-row*126>=98)) return;
	int fx=(int)((x-ix)*16),fy=(int)((y-iy)*16);
	iy+=room_inset;
	if (iy>=LIGHT_H-2) return;
	for (int j=0;j<3;j++) {
		int py=upside_down?LIGHT_H-1-iy-j:iy+j;
		byte *p=(byte*)dst->pixels+py*dst->pitch+ix*3;
		int wy=j==1?16:j==0?16-fy:fy;
		for (int i=0;i<3;i++,p+=3) {
			int wx=i==1?16:i==0?16-fx:fx;
			int a=(strength*wx*wy)>>8;
			p[0]+=((255-p[0])*a)>>8;
			p[1]+=((255-p[1])*a*(ember?8:14))>>12;
			p[2]+=((255-p[2])*a*(ember?2:gold?9:14))>>12;
		}
	}
}

static void draw_room_particles(SDL_Surface *dst,bool palace,int flames,Uint32 frame) {
	// Stagger birth times and lifespans by room. Each trajectory fades out
	// before wrapping, with a different starting point on the next cycle.
	Uint32 room=current_level*31u+drawn_room;
	for (int i=0;i<64;i++) {
		Uint32 id=room*701u+i*197u;
		int life=94+id%73;
		Uint32 t=frame+id*11u;
		int age=t%life;
		Uint32 cycle=t/life;
		float phase=age*0.06f+(id%97);
		float x=(id*137u+cycle*251u)%LIGHT_W + age*0.23f + 5*sinf(phase);
		float y=(id*83u+cycle*139u)%LIGHT_H + age*0.12f + 4*cosf(phase*0.7f);
		int fade=MIN(24,MIN(age,life-age));
		int amount=(26+id%32)*fade/24;
		mote(dst,x,y,amount,false,palace);
	}
	for (int n=0;n<flames;n++) {
		int x=flame_centers[n].x,y=flame_centers[n].y;
		if (x<0 || x>=LIGHT_W || y<0 || y>=LIGHT_H) continue;
		int row=MIN(2,y/126);
		// Sparks dissipate below the underside of an overhead platform.
		bool ceiling=row>0 && light_shape(drawn_room,x/64,row-1)!=OPEN_SPACE;
		for (int i=0;i<3;i++) {
			Uint32 t=frame+room*7u+x*3u+y+i*11u;
			int age=t%34;
			if (age>=22) continue;
			float drift=sinf((t/34%59)+age*0.24f);
			float px=x+(i-1)*4+drift*(2+age*0.3f);
			float py=y-7-age*(2.5f-age*0.036f);
			int fade=MIN(6,MIN(age,22-age));
			if (ceiling || !row) fade=MIN(fade,(int)(py-row*126));
			mote(dst,px,py,fade*31,true,true);
		}
	}
}
