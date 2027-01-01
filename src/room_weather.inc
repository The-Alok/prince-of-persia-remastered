// SPDX-License-Identifier: GPL-3.0-or-later
// All coordinates here are physical pixels, before the upside-down flip.
static byte *weather_pixel(SDL_Surface *dst,int x,int y) {
	y+=room_inset;
	if (upside_down) y=LIGHT_H-1-y;
	return (byte*)dst->pixels+y*dst->pitch+3*x;
}

static byte weather_tile(int room,int col,int row,byte *mod) {
	int index=(room-1)*30+row*10+col;
	byte tile=level.fg[index]&31;
	*mod=level.bg[index];
	resolve_tile_appearance(&tile,mod);
	return tile;
}

static void water_pixel(SDL_Surface *dst,int x,int y,int a) {
	if (x<0 || x>=LIGHT_W || y<0 || y>=LIGHT_H-room_inset) return;
	byte *p=weather_pixel(dst,x,y);
	p[0]+=((255-p[0])*a*5)>>11;
	p[1]+=((255-p[1])*a*7)>>11;
	p[2]+=((255-p[2])*a)>>8;
}

static bool drip_site(unsigned key, int *cx, int *start, int *end) {
	// Pick one uninterrupted path from a solid underside to a safe landing.
	// A room-specific phase prevents every room starting with the same drop.
	for (int i=0;i<20;i++) {
		int cell=(key+i)%20,col=cell%10,row=cell/10;
		byte mod;
		byte roof=weather_tile(drawn_room,col,row,&mod);
		if (roof!=tiles_1_floor && roof!=tiles_20_wall) continue;
		int below=row+1;
		byte landing=weather_tile(drawn_room,col,below,&mod);
		if (landing==tiles_0_empty && below==1)
			landing=weather_tile(drawn_room,col,++below,&mod);
		if (landing!=tiles_1_floor && landing!=tiles_14_debris) continue;

		*cx=col*64+14+key%15;
		*start=(row+1)*126+2;
		*end=below*126+96;
		return true;
	}
	return false;
}

bool sands_wet_floor(int x, int row) {
	int cx, start, end;
	return drip_site(current_level*41u+drawn_room*17u,&cx,&start,&end) &&
	       end/126 == row && abs(x-cx) <= 24;
}

static int drip_frame(SDL_Surface *dst,Uint32 frame) {
	unsigned key=current_level*41u+drawn_room*17u;
	int t=(frame+key)%(77+key%37),x,top,bottom;
	if (t>=27 || !drip_site(key,&x,&top,&bottom)) return -1;
	int age=MAX(0,t-6),y=top+age*age;
	if (near_actor(&Kid,x,MIN(y,bottom)) || near_actor(&Guard,x,MIN(y,bottom))) return -1;
	// A null target queries the impact without drawing or advancing time.
	if (!dst) return y>=bottom && (age-1)*(age-1)<bottom-top ? x : -1;
	if (y<bottom) {
		int a=MIN(220,32+t*30);
		for (int j=0;j<MIN(7,2+age/2);j++) {
			water_pixel(dst,x,y-j,a);
			water_pixel(dst,x+1,y-j,a/2);
			a=a*3/4;
		}
	} else {
		int dt=age-(int)ceilf(sqrtf(bottom-top));
		if (dt>=5) return -1;
		for (int side=-1;side<=1;side+=2) {
			int dx=side*(1+dt*2),a=185-dt*34;
			water_pixel(dst,x+dx,bottom-dt*(4-dt),a);
			water_pixel(dst,x+dx+side,bottom,a/2);
		}
	}
	return -1;
}

int room_drip_impact(void) {
	return drip_frame(NULL,particle_frame);
}

static void sunbeam(SDL_Surface *dst,int cx,int top) {
	// Trace parallel rays from the window. Stop each ray on contact with
	// masonry or the first platform. A soft edge keeps the stone visible.
	for (int offset=-32;offset<=32;offset++) {
		int gain=MIN(42,(32-abs(offset))*2);
		gain+=MAX(0,13-abs(offset+11)*2);
		int last=-1;
		byte shape=OPEN_SPACE;
		for (int d=0;d<220 && top+d<LIGHT_H-room_inset;d++) {
			int x=cx+offset+d/2,y=top+d;
			if (x<0 || x>=LIGHT_W) break;
			int row=MIN(2,y/126),cell=row*10+x/64;
			if (last!=cell) {
				shape=light_shape(drawn_room,x/64,row);
				last=cell;
			}
			int h=y-row*126;
			if (shape==MASONRY || (shape!=OPEN_SPACE && h>=104)) break;
			int a=gain*MIN(40,d)/40*(220-d)/220;
			if (shape!=OPEN_SPACE && h>=94) a=a*(104-h)/10;
			byte *p=weather_pixel(dst,x,y);
			p[0]+=((255-p[0])*a)>>8;
			p[1]+=((255-p[1])*a*13)>>12;
			p[2]+=((255-p[2])*a*7)>>12;
		}
	}
}

static void draw_sunbeams(SDL_Surface *dst) {
	if (sands_is_palace_scene()) {
		const SDL_Rect *windows;
		int count=sands_palace_windows(&windows);
		for (int i=0;i<count;i++)
			sunbeam(dst,windows[i].x+windows[i].w/2,windows[i].y+windows[i].h/3);
		return;
	}
	// Like draw_tile_right, empty tile modifier 3 draws window 126 in
	// the next column, including the left neighbor at a room boundary.
	for (int row=0;row<3;row++) for (int col=0;col<10;col++) {
		int room=col ? drawn_room : level.roomlinks[drawn_room-1].left;
		if (room<1 || room>ROOMCOUNT) continue;
		byte mod;
		if (weather_tile(room,col?col-1:9,row,&mod)==tiles_0_empty && mod==3 &&
		    light_shape(drawn_room,col,row)!=MASONRY)
			sunbeam(dst,col*64+32,row*126+42);
	}
}
