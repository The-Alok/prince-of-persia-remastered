// SPDX-License-Identifier: GPL-3.0-or-later
// Sands Reimagined only. Events are local to a visit, outside save/replay data.
// Simulation advances their age. Redraws only sample the current age.
enum fx_kind { FX_BLOOD, FX_BONE, FX_WISP, FX_PARRY, FX_DUST, FX_RECOIL, FX_WATER,
               FX_CHIPS, FX_LINTEL, FX_GLASS, FX_POTION, FX_STAIN };
typedef struct {
	enum fx_kind kind;
	int x, y, dir, age, life, strength, floor, owner;
} sands_event;
static struct {
	int room, level, count, last_pose;
	sands_event events[32];
} fx;

void sands_fx_reset(void) {
	memset(&fx, 0, sizeof(fx));
}

static bool fx_here(void) {
	return fx.room && fx.room == drawn_room && fx.level == current_level &&
	       !is_cutscene && !is_ending_sequence && uses_sands_time();
}

static int fx_x(const char_type *actor) {
	// X280 body anchor -> X320 logical screen -> 640-wide physical pixels.
	return 2 * calc_screen_x_coord(2 * actor->x - 116);
}

static int fx_floor(int row) {
	return 2 * y_land[row + 1] + MAC_ACTOR_FLOOR_DY;
}

static void fx_emit(enum fx_kind kind, int x, int y, int dir, int life, int strength,
                    int floor, int owner) {
	if (fx.count == COUNT(fx.events)) {
		// Prefer a new impact over the oldest cosmetic event in a crowded room.
		memmove(fx.events, fx.events + 1, (--fx.count) * sizeof(sands_event));
	}
	fx.events[fx.count++] = (sands_event){kind,x,y,dir,0,life,strength,floor,owner};
}

void sands_fx_step(void) {
	if (!fx_here() || is_blind_mode) {
		if (fx.room) sands_fx_reset();
		if (!uses_sands_time() || is_cutscene || is_ending_sequence || is_blind_mode ||
		    drawn_room < 1 || drawn_room > ROOMCOUNT || current_level < 1 || current_level > 14) return;
		fx.room = drawn_room;
		fx.level = current_level;
	}
	fx.last_pose = Kid.frame;
	int out = 0;
	for (int i = 0; i < fx.count; ++i) {
		sands_event e = fx.events[i];
		if (e.kind != FX_STAIN && ++e.age >= e.life) {
			if (e.kind != FX_BLOOD || !e.strength) continue;
			e.kind = FX_STAIN;
		}
		fx.events[out++] = e;
	}
	fx.count = out;
}

static bool fx_actor(const char_type *a) {
	return fx_here() && a->room == drawn_room && a->curr_row >= 0 && a->curr_row < 3 &&
	       a->direction != dir_56_none && a->charid != charid_24_mouse;
}

void sands_fx_hit(const char_type *victim) {
	if (!fx_actor(victim)) return;
	bool kid = victim->charid == charid_0_kid;
	bool fatal = kid ? hitp_curr + hitp_delta <= 0 : guardhp_curr + guardhp_delta <= 0;
	int dir = (kid ? Guard.direction : Kid.direction) == dir_0_right ? 1 : -1;
	int x = fx_x(victim), floor = fx_floor(victim->curr_row);
	enum fx_kind kind = victim->charid == charid_4_skeleton ? FX_BONE :
	                    victim->charid == charid_1_shadow ? FX_WISP : FX_BLOOD;
	fx_emit(kind, x, floor - 45, dir, 6, fatal, floor, victim->charid);
	fx_emit(FX_RECOIL, x + dir * 15, floor, dir, 4, 1, floor, victim->charid);
}

static bool fx_replaces_hit(int owner) {
	if (!fx_here()) return false;
	for (int i = 0; i < fx.count; ++i) {
		const sands_event *e = &fx.events[i];
		if (e->age || e->kind > FX_WISP) continue;
		if (e->owner == owner) return true;
		// Level 12 mirrors damage onto Kid. Avoid a second, unrelated star.
		if (owner == charid_0_kid && current_level == 12 && e->kind == FX_WISP &&
		    hitp_delta == guardhp_delta) return true;
	}
	return false;
}

void sands_fx_parry(void) {
	if (!fx_actor(&Kid) || !fx_actor(&Guard)) return;
	// check_hurting has resolved Char and Opp but has not saved them yet.
	int dir = Char.direction == dir_0_right ? 1 : -1;
	int floor = fx_floor(Kid.curr_row);
	fx_emit(FX_PARRY, (fx_x(&Kid) + fx_x(&Guard))/2, floor - 48, dir, 4, 0, floor, 0);
}

void sands_fx_land(const char_type *actor, int speed) {
	if (!fx_actor(actor)) return;
	int x = fx_x(actor), y = fx_floor(actor->curr_row);
	int dir = actor->direction == dir_0_right ? 1 : -1;
	enum fx_kind kind = FX_DUST;
#ifdef USE_LIGHTING
	if (!mac_is_palace() && sands_wet_floor(x, actor->curr_row)) kind = FX_WATER;
#endif
	fx_emit(kind, x, y, dir, 5, 1 + MIN(3, abs(speed)/9), y, actor->charid);
}

void sands_fx_movement(void) {
	if (!fx_actor(&Kid) || Kid.frame == fx.last_pose) return;
	if (Kid.frame == frame_27_standing_jump_12 || Kid.frame == frame_44_running_jump_5)
		sands_fx_land(&Kid, 10);
	if (Kid.frame == frame_54_runturn) {
		int dir = Kid.direction == dir_0_right ? 1 : -1;
		int floor = fx_floor(Kid.curr_row);
		fx_emit(FX_DUST, fx_x(&Kid), floor, -dir, 5, 2, floor, 0);
	}
}

void sands_fx_drink(int type) {
	if (!fx_actor(&Char) || type < 1 || type > 6) return;
	int floor = fx_floor(Char.curr_row);
	fx_emit(FX_POTION, fx_x(&Char), floor - 28, 1, 8, type, floor, 0);
}

void sands_fx_tile(int room, int pos, int tile) {
	if (!fx_here() || room != drawn_room || pos < 0 || pos >= 30) return;
	int x = pos % 10 * 64, y = pos / 10 * 126;
	if (tile == tiles_11_loose) fx_emit(FX_CHIPS, x + 32, y + 123, 1, 5, 0, y + 234, 0);
	if (tile == tiles_4_gate) fx_emit(FX_LINTEL, x + 65, y + 7, 1, 6, 0, y + 108, 0);
	if (tile == tiles_13_mirror) fx_emit(FX_GLASS, x + 18, y + 47, -1, 7, 0, fx_floor(pos/10), 0);
}

// Find the actual steel at impact. Weapon X is already logical X320, and
// the signed SHPD origin and grip corrections are in physical pixels.
typedef struct { SDL_Point point[256]; int count; } blade_pixels;

static void fx_blade(const objtable_type *part, blade_pixels *out) {
	SDL_Surface *s = get_image(part->chtab_id, part->id);
	short ox, oy;
	if (!s || s->format->BytesPerPixel != 1 || !get_native_image_origin(s, &ox, &oy)) return;
	if (SDL_MUSTLOCK(s) && SDL_LockSurface(s)) return;
	int ax = 2*(part->xh*8 + part->xl) + part->render_dx;
	int ay = 2*part->y + part->render_dy - oy;
	for (int y = 0; y < s->h; ++y) for (int x = 0; x < s->w; ++x) {
		byte c = *((byte*)s->pixels + y*s->pitch + x);
		if (!c || out->count == COUNT(out->point)) continue;
		SDL_Color rgb = s->format->palette->colors[c];
		if (rgb.b < 130 || rgb.r > rgb.b + 12) continue;
		int px = ax + (part->direction == dir_0_right ? ox-x : x-ox);
		if (px < 2*part->clip.left || px >= 2*part->clip.right ||
		    ay+y < 2*part->clip.top || ay+y >= 2*part->clip.bottom) continue;
		out->point[out->count++] = (SDL_Point){px,ay+y};
	}
	if (SDL_MUSTLOCK(s)) SDL_UnlockSurface(s);
}

/* Reuse the same SHPD-corrected weapon pixels as the parry. Skip guard
 * weapons, and convert the selected point to the presented room once. */
bool sands_pickup_tip(SDL_Point *tip) {
	if (Kid.room != drawn_room || Kid.frame < frame_229_found_sword ||
	    Kid.frame > frame_231_sheathe) return false;
	bool prince = false;
	for (int i = 0; i < objtable_count && i < COUNT(objtable); ++i) {
		const objtable_type *part = &objtable[i];
		if (part->obj_type <= 2) prince = part->obj_type == 0;
		if (!prince || part->obj_type != 3) continue;
		blade_pixels blade = {0};
		fx_blade(part, &blade);
		if (!blade.count) continue;
		*tip = blade.point[0];
		for (int j = 1; j < blade.count; ++j)
			if (blade.point[j].y < tip->y) *tip = blade.point[j];
		tip->y += NATIVE_EDGE_HEIGHT;
		return true;
	}
	return false;
}

static void fx_anchor(sands_event *e) {
	blade_pixels blades[2] = {0};
	int owner = -1;
	for (int i = 0; i < objtable_count && i < COUNT(objtable); ++i) {
		const objtable_type *o = &objtable[i];
		if (o->obj_type <= 2) owner = o->obj_type != 0;
		if (o->obj_type == 3 && owner >= 0) fx_blade(o, &blades[owner]);
	}
	// The owner of a hit is the victim. Use the other actor's tip.
	// A parry always compares the guard blade against the Prince's.
	bool guard_striking = e->kind == FX_PARRY || e->owner == charid_0_kid;
	blade_pixels *a = &blades[guard_striking], *b = &blades[0];
	int best = 1000000;
	for (int i = 0; i < a->count; ++i) {
		SDL_Point p = a->point[i];
		if (e->kind != FX_PARRY) {
			if (-p.x * e->dir < best) {
				best = -p.x * e->dir;
				e->x = p.x; e->y = p.y;
			}
			continue;
		}
		for (int j = 0; j < b->count; ++j) {
			SDL_Point q = b->point[j];
			int dx = p.x-q.x, dy = p.y-q.y;
			if (dx*dx + dy*dy < best) {
				best = dx*dx + dy*dy;
				e->x = (p.x+q.x)/2; e->y = (p.y+q.y)/2;
			}
		}
	}
}

static void fx_pixel(int x, int y, Uint32 rgb, int alpha) {
	SDL_Surface *s = current_target_surface;
	SDL_Rect r = s->clip_rect;
	if (x < r.x || y < r.y || x >= r.x+r.w || y >= r.y+r.h || alpha <= 0) return;
	byte *p = (byte*)s->pixels + y*s->pitch + 3*x;
	for (int c = 0; c < 3; c++) {
		int value = (rgb >> (16-8*c)) & 255;
		p[c] += (value-p[c])*alpha/255;
	}
}

static void fx_fleck(int x, int y, Uint32 color, int a) {
	fx_pixel(x,y,color,a);
	fx_pixel(x+1,y,color,a*3/4);
	fx_pixel(x,y+1,color,a/2);
}

// The flash spills out from the point of contact across the rear stone.
static void fx_sheen(const sands_event *e) {
	if (e->age > 1) return;
	int gain = (e->age ? 26 : 89) * (enable_flash ? 2 : 1) / 2;
	for (int dy = -47; dy <= 47; ++dy) for (int dx = -66; dx <= 66; ++dx) {
		int y = e->y+dy, x = e->x+dx;
		if (y < e->floor-104 || y >= e->floor-10) continue;
		int fall = 256 - (dx*dx + 2*dy*dy)/17;
		if (fall > 0) fx_pixel(x,y,0xffefb1,gain*fall*fall/65536);
	}
}

// Light the facing edges and existing highlights of each fighter after
// ambient shading. Sample the flipped, clipped sprite inside its own peel.
static void fx_parry_reflection(SDL_Surface *image, int left, int top, int table) {
	SDL_Surface *s=current_target_surface;
	if (!fx.count || (table!=id_chtab_2_kid && table!=id_chtab_5_guard) ||
	    !fx_here() || is_blind_mode || s!=offscreen_surface || s->format->format!=SDL_PIXELFORMAT_RGB24 ||
	    image->format->BytesPerPixel!=1) return;
	for (int i=0;i<fx.count;i++) {
		const sands_event *e=&fx.events[i];
		if (e->kind!=FX_PARRY || e->age>1) continue;
		if (SDL_MUSTLOCK(image) && SDL_LockSurface(image)) return;
		SDL_Rect bounds={left,top,image->w,image->h}, area;
		SDL_IntersectRect(&bounds,&s->clip_rect,&area);
		int dir=e->x>=left+image->w/2 ? 1 : -1;
		int gain=(e->age ? 78 : 255)/(enable_flash ? 1 : 2);
		for (int y=area.y;y<area.y+area.h;y++) {
			const byte *row=(byte*)image->pixels+(y-top)*image->pitch;
			for (int x=area.x;x<area.x+area.w;x++) {
				int u=x-left, dx=e->x-x, dy=e->y-y;
				int fall=11000-dx*dx-2*dy*dy;
				if (!row[u] || fall<=0) continue;
				bool rim=u+dir<0 || u+dir>=image->w || !row[u+dir];
				byte *p=(byte*)s->pixels+y*s->pitch+x*3;
				int light=rim ? 255 : MIN(230,32+(p[0]+p[1]+p[2])/3);
				int a=gain*fall/11000*fall/11000*light/255;
				p[0]=MIN(255,p[0]+a);
				p[1]=MIN(255,p[1]+a*21/20);
				p[2]=MIN(255,p[2]+a*(rim ? 11 : 7)/10);
			}
		}
		if (SDL_MUSTLOCK(image)) SDL_UnlockSurface(image);
	}
}

static bool fx_supported(int x, int y) {
	int row = y / 126;
	if (row < 0 || row > 2 || x < 0 || x >= 640) return false;
	int col = (x - 2*((row+1)*126 + MAC_ACTOR_FLOOR_DY-y) + 64)/64 - 1;
	if (col < 0 || col >= 10) return false;
	int pos = (drawn_room-1)*30 + row*10 + col;
	byte tile = level.fg[pos] & 31, mod = level.bg[pos];
	return tile_is_floor(resolve_tile_appearance(&tile,&mod));
}

// A dense, translucent burst at the blade tip. Use fixed spatial noise
// so repeated draws stay identical without touching the simulation RNG.
static void fx_mist(const sands_event *e) {
	int t = e->age;
	if (t > 3) return;
	int radius = 10 + 3*t + 3*e->strength;
	for (int y=-radius; y<=radius; ++y) for (int x=-radius; x<=radius; ++x) {
		unsigned grain = (unsigned)(x*733+y*991+t*271)*2654435761u >> 24;
		int density = 255 - (x*x+y*y)*255/(radius*radius) - grain/2;
		if (density <= 0) continue;
		int dx = x - y/3 + (e->strength ? 4 : -3);
		fx_pixel(e->x+e->dir*dx,e->y+y-4-t,grain<90 ? 0xb3110c : 0xe32415,
		         density*(4-t)/5);
	}
}

static void fx_spray(const sands_event *e) {
	int t = e->age;
	if (e->kind == FX_STAIN) {
		for (int i = 0; i < 5; ++i) {
			int x = e->x + e->dir*(i*9-8), y = e->floor - i%3;
			if (fx_supported(x,y)) {
				fx_fleck(x,y,0x680d12,215);
				fx_pixel(x-1,y,0x94191b,175);
			}
		}
		return;
	}
	if (e->kind == FX_BLOOD) fx_mist(e);
	if (!t && e->kind == FX_BLOOD)
		for (int i = 0; i < 5; ++i) fx_fleck(e->x-i*e->dir,e->y+i/3,0xb60916,235-i*22);
	for (int i = 0; i < (e->strength ? 18 : 9); ++i) {
		int v = i*7%11 - (e->strength ? 3 : 8);
		int x = e->x + e->dir*(v*(t+1) + (e->strength ? 6 : -1));
		int y = e->y + 3*t*t - (i*5%13)*(t+1);
		int a = MIN(255, (6-t)*68);
		if (e->kind == FX_BLOOD) a = a*2/3;
		if (e->kind == FX_WISP) {
			y = e->y - t*6 - i*5%15;
			x = e->x + e->dir*(v*3 - 2*t) + ((i+t)%4-2)*2;
			fx_fleck(x,y,0x9d51dd,a);
			fx_fleck(x+1,y+2,0xc083ff,a*2/3);
			fx_fleck(x+1,y+4,0x752a9f,a/3);
		} else if (y < e->floor) {
			bool bone = e->kind == FX_BONE;
			fx_fleck(x,y,bone ? 0xe8d4ab : 0xb30614,a);
			fx_pixel(x,y-1,bone ? 0xfff3d3 : 0xff3b24,a);
			if (i%3 == 0) fx_fleck(x-e->dir,y-1,bone ? 0xb79d74 : 0xc4111b,a);
			if (!bone && t < 2 && i%3 != 1) {
				// A tapered streak breaks up into individual falling drops.
				int length = (e->strength ? 6 : 4) - 2*t;
				for (int j = 1; j <= length; ++j)
					fx_pixel(x-(v>0?1:-1)*e->dir*j, y+j/2,0xcd0a17,a-j*25);
			}
		}
	}
}

static void fx_sparks(const sands_event *e) {
	// Short, unequal incandescent filings fan up towards the defender.
	static const int rays[][2] = {{2,-12},{6,-18},{9,-10},{16,-16},{17,-9},{22,-7},{12,-2},{5,3}};
	int t = e->age;
	int gain = enable_flash ? 255 : 155;
	for (int i = 0; i < COUNT(rays); ++i) {
		int dx = rays[i][0], dy = rays[i][1];
		int n = MAX(dx,abs(dy));
		for (int j = t ? n-3 : 0; j <= n; ++j) {
			int x = e->x + e->dir*(dx*j/n + t*dx/3);
			int y = e->y + dy*j/n + t*dy/4 + 3*t*t;
			int a = gain*(4-t)/4;
			fx_pixel(x,y,0xfffdab,a);
			fx_pixel(x,y+1,0xffbc39,a*2/3);
			if (j*2 < n) fx_pixel(x,y-1,0xffffe1,a);
		}
	}
	if (!t) for (int y=-6; y<=6; y++) for (int x=-6; x<=6; x++)
		fx_pixel(e->x+x,e->y+y,0xffffde,gain*(36-x*x-y*y)/36);
}

static void fx_particles(const sands_event *e) {
	static const Uint32 potion[] = {0,0xff5648,0xff8469,0x89f7b4,0x8cf990,0x6096ff,0x83bcff};
	int t = e->age, a = 230*(e->life-t)/e->life;
	int n = (e->kind == FX_DUST || e->kind == FX_RECOIL) ? 5+3*e->strength : 12;
	for (int i = 0; i < n; ++i) {
		int u = (i*17+e->x+640)%23-11, v = (i*7+e->y+384)%13;
		int x = e->x + u, y = e->y;
		switch (e->kind) {
		case FX_WATER:
			x += u*t/2;
			y -= (v+3)*(t+1)*(4-t)/8;
			fx_fleck(x,y,0x80caff,a);
			fx_pixel(x,y-1,0xf6ffff,a);
			break;
		case FX_RECOIL:
		case FX_DUST:
			x += (u+e->dir*3)*t/3;
			y -= (v+1)*(t+1)*(e->strength+1)/16;
			if (!fx_supported(x,e->floor)) break;
			for (int j = -1; j <= 1; j++)
				fx_fleck(x+j,y+abs(j),mac_is_palace()?0xe6bc8b:0xc4b6a5,a/(2+abs(j)));
			fx_pixel(x,y-1,0xf7deb7,a/2);
			break;
		case FX_POTION:
			x += u + (t+i)%4;
			y -= 6*t + v*2;
			fx_fleck(x,y,potion[e->strength],a);
			if ((i+t)%3 == 0) fx_pixel(x,y-1,0xfffbe5,a);
			break;
		case FX_GLASS:
			x += u*t/2 + e->dir*t*4;
			y += 2*t*t - v*t/2 + u*3;
			if (y >= e->floor) break;
			fx_fleck(x,y,0x93cbdf,a);
			fx_pixel(x+(i+t)%3-1,y-1,0xf1ffff,a);
			fx_pixel(x+1,y+2,0x67a8bd,a/2);
			break;
		case FX_CHIPS:
		case FX_LINTEL:
			x += u + u*t/4;
			y += v + 2*t*t;
			if (y >= e->floor) break;
			if (e->kind == FX_CHIPS) {
				fx_fleck(x,y,mac_is_palace()?0x90674b:0x555864,a);
				fx_pixel(x,y-1,0xe0c99e,a);
			} else {
				fx_fleck(x,y,0xe3c199,a*2/3);
				fx_fleck(x+1,y-2,0xe3c199,a/3);
			}
			break;
		default: break;
		}
	}
}

// The visual centre of a leaning actor can be well away from its gameplay
// anchor. Settle dust, drops and potion motes on the submitted sprite once.
static void fx_body_anchor(sands_event *e) {
#ifdef USE_LIGHTING
	if (e->kind != FX_DUST && e->kind != FX_RECOIL && e->kind != FX_WATER && e->kind != FX_POTION) return;
	for (int j = 0; j < objtable_count && j < COUNT(objtable); ++j) {
		const objtable_type *body = &objtable[j];
		if (body->obj_type != (e->owner == charid_0_kid ? 0 : 2) || body->id == 255) continue;
		int center, width, sole = e->floor;
		if (!shadow_feet(body,&center,&width,&sole) || abs(sole-e->floor) >= 12) return;
		e->x = center + (e->kind == FX_RECOIL ? e->dir*width/2 : 0);
		e->floor = sole;
		e->y = sole - (e->kind == FX_POTION ? 28 : 0);
		return;
	}
#endif
}

// Reserve a single reversible rectangle per pass. The wall and settled
// marks precede MID. Flying particles follow MID but remain behind FORE.
static void draw_sands_fx(bool behind) {
	SDL_Surface *s = current_target_surface;
	if (!fx.count || !fx_here() || is_blind_mode || s != offscreen_surface ||
	    s->w != 640 || s->h != 384 || s->format->format != SDL_PIXELFORMAT_RGB24 ||
	    peels_count + (behind ? midtable_count : 0) >= COUNT(peels_table)) return;
	SDL_Rect area = {0}, clip = s->clip_rect;
	for (int i = 0; i < fx.count; ++i) {
		sands_event *e = &fx.events[i];
		if (behind && !e->age) {
			if (e->kind <= FX_PARRY) fx_anchor(e);
			else fx_body_anchor(e);
		}
		bool background = e->kind == FX_STAIN || (e->kind == FX_PARRY && e->age < 2);
		if (behind ? !background : e->kind == FX_STAIN) continue;
		SDL_Rect bounds = {e->x-70, e->y-78, 141, 173};
		if (e->kind == FX_STAIN) bounds = (SDL_Rect){e->x-40,e->floor-4,81,8};
		SDL_UnionRect(&bounds, &area, &area);
	}
	if (!SDL_IntersectRect(&clip,&area,&area)) return;
	rect_type dirty = {area.y/2, area.x/2, (area.y+area.h+1)/2, (area.x+area.w+1)/2};
	add_peel(dirty.left,dirty.right,dirty.top,dirty.bottom-dirty.top);
	if (need_drects) add_drect(&dirty);
	if (SDL_MUSTLOCK(s) && SDL_LockSurface(s)) return;
	for (int i = 0; i < fx.count; ++i) {
		const sands_event *e = &fx.events[i];
		if (behind) {
			if (e->kind == FX_PARRY) fx_sheen(e);
			if (e->kind == FX_STAIN) fx_spray(e);
		} else if (e->kind == FX_PARRY) fx_sparks(e);
		else if (e->kind <= FX_WISP) fx_spray(e);
		else if (e->kind != FX_STAIN) fx_particles(e);
	}
	if (SDL_MUSTLOCK(s)) SDL_UnlockSurface(s);
}

// Restrict the glint to silver pixels of a just-blitted weapon. KIDSTOW
// includes the arm and white trousers. Its cool steel has blue above red.
enum steel_effect { STEEL_DRAW, STEEL_STOW, STEEL_JAW, STEEL_STAIN };
static void fx_polish(SDL_Surface *image, int left, int top, enum steel_effect effect, bool flipped) {
	bool jaw = effect == STEEL_JAW;
	int phase = 2 + ((int)Kid.frame-frame_233_sheathe)*5/7;
	SDL_Surface *s = current_target_surface;
	if (!fx_here() || s != offscreen_surface || s->h != 384 ||
	    s->format->format != SDL_PIXELFORMAT_RGB24 || image->format->BytesPerPixel != 1) return;
	if (SDL_MUSTLOCK(image) && SDL_LockSurface(image)) return;
	if (SDL_MUSTLOCK(s) && SDL_LockSurface(s)) {
		if (SDL_MUSTLOCK(image)) SDL_UnlockSurface(image);
		return;
	}
	for (int y = 0; y < image->h; ++y) for (int x = 0; x < image->w; ++x) {
		byte index = *((byte*)image->pixels + y*image->pitch + x);
		if (!index) continue;
		SDL_Color c = image->format->palette->colors[index];
		// The drawing blade is painted directly in the warm body palette.
		// Restrict KID610 and KID611 to the metal silhouettes, measured
		// from the unflipped sprites. Earlier draw poses have no exposed tip.
		int u = flipped ? image->w-1-x : x;
		if (effect == STEEL_DRAW) {
			if (c.b < 115 || c.r-c.b > 60) continue;
			if (Kid.frame == frame_209_draw_3 && !(u >= 40 && y >= 17 && y <= 23)) continue;
			if (Kid.frame == frame_210_draw_4 && !(u >= 14 && u <= 37 && y <= 9 && (y <= 2 || u+y <= 26))) continue;
			fx_pixel(left+x,top+y,0xcaf4ff,enable_flash ? 210 : 116);
			continue;
		}
		if (jaw ? (index > 144 || index < 48) : (c.b < 114 || c.r < 94 || c.b <= c.r)) continue;
		if (effect == STEEL_STAIN) {
			if (u < 6)
				fx_pixel(left+x,top+y,0x9d0010,185);
			continue;
		}
		int d = jaw ? abs(((top+y)%126) + (left+x)%64/2 - 64) :
		              abs((u+y)*10/(image->w+image->h) - phase)*2;
		if (d < 5) fx_pixel(left+x,top+y,0xf3fcff,(5-d)*(enable_flash?39:17));
	}
	if (SDL_MUSTLOCK(s)) SDL_UnlockSurface(s);
	if (SDL_MUSTLOCK(image)) SDL_UnlockSurface(image);
}

static void fx_draw_weapon(SDL_Surface *image, int x, int y, int table, bool stowed, bool flipped) {
	if (!fx_here() || !fx_actor(&Kid)) return;
	if (table == id_chtab_0_sword && fx.count) {
		for (int i = 0; i < fx.count; ++i) {
			const sands_event *e = &fx.events[i];
			if (e->kind != FX_BLOOD || e->age != 1 || flipped != (e->dir == 1)) continue;
			// One retreat pose retains a trace of red on the moving tip.
			fx_polish(image,x,y,STEEL_STAIN,flipped);
		}
	}
	if (flipped != (Kid.direction == dir_0_right)) return;
	int pose = Kid.frame;
	if (table == id_chtab_2_kid && (pose == frame_209_draw_3 || pose == frame_210_draw_4))
		fx_polish(image,x,y,STEEL_DRAW,flipped);
	else if ((table == id_chtab_0_sword || stowed) &&
	         pose >= frame_233_sheathe && pose <= frame_240_sheathe)
		fx_polish(image,x,y,STEEL_STOW,flipped);
}

// Shift the premultiplied RGB row and its matching opacity indices together.
// Lock the wick to its bracket. The private clearing matte stays the same size.
int sands_bend_flame(Uint32 *pixels, int width, int x, int y, int row) {
	if (width != 31 || Kid.frame < frame_7_run || Kid.frame > frame_14_run || !fx_actor(&Kid) ||
	    abs(fx_floor(Kid.curr_row) - (y+18) - 80) > 42 || row >= 24) return 0;
	int distance = abs(fx_x(&Kid) - (x+15));
	if (distance >= 58) return 0;
	int shift = (Kid.direction == dir_0_right ? 1 : -1) * ((58-distance)*(24-row)*5/(58*24));
	if (shift) {
		int start = MAX(0,shift), size = width-abs(shift);
		memmove(pixels+start,pixels+start-shift,size*sizeof(Uint32));
		for (int i = 0; i < abs(shift); ++i) pixels[shift > 0 ? i : size+i] = 0xff000000;
	}
	return shift;
}
