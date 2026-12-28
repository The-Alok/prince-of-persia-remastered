/* Optional Sands scenery. Shared draw entrypoints dispatch palace scenes to
 * sands_palace.c; the dungeon implementation below remains scene-local.
 * Presentation only; no game state or RNG. */
#include "common.h"
#include "pak.h"
#include <math.h>
extern const piece tile_table[31];

static SDL_Surface* dungeon_backdrop;
static SDL_Surface* dungeon_trim;
static SDL_Surface* dungeon_lower_bridge;
static Uint32* floor_light;
static byte* floor_masks[170];
static int floor_mask_sizes[170];
static byte floor_mask_loaded[170];
static SDL_Surface* gate_stone;
static byte* gate_posts[23];
static int gate_post_sizes[23];
static byte gate_posts_loaded[23];
static byte* wall_stones;
static byte* flame_opacity;
static int visual_wall(int room, int col, int row);

static Uint32 wall_block_hash(int course, int brick) {
	/* Private visual variation: stable on revisits, never gameplay RNG. */
	Uint32 h = (Uint32)current_level * 0x9E3779B9u ^ (Uint32)drawn_room * 0x85EBCA6Bu ^
	           (Uint32)(course + 11) * 0xC2B2AE35u ^ (Uint32)(brick + 17) * 0x27D4EB2Fu;
	h ^= h >> 16; h *= 0x7FEB352Du; h ^= h >> 15; h *= 0x846CA68Bu;
	return h ^ (h >> 16);
}

static Uint32 shade_wall_block(Uint32 wall, int x, int y) {
	if (!(wall >> 24) || !wall_stones) return wall;
	/* The mask follows the CURRENT painted small-stone silhouettes. Its
	 * broad middle course is one continuous block, not a staggered grid. */
	int u=x%64,v=(y+2)%126;
	if(!wall_stones[v*64+u]) return wall;
	int course=(y+2)/126*3+(v<63 ? 0 : 2),brick=x/64;
	Uint32 h=wall_block_hash(course,brick);
	if(h%7) return wall;
	int shade=170+(h>>8)%29;
	int r=((wall>>16)&255)*shade/255;
	int g=((wall>>8)&255)*shade/255;
	int b=(wall&255)*shade/255;
	return (wall&0xFF000000u)|(r<<16)|(g<<8)|b;
}

static int flanked_recess(int room, int col, int row) {
	int left = col ? room : level.roomlinks[room - 1].left;
	int right = col < 9 ? room : level.roomlinks[room - 1].right;
	return !visual_wall(room, col, row) &&
	       visual_wall(left, col ? col - 1 : 9, row) &&
	       visual_wall(right, col < 9 ? col + 1 : 0, row);
}

static int platform_cap(int room, int col, int row) {
	if (row < 0) { room = level.roomlinks[room - 1].up; row = 2; }
	if (room < 1 || room > 24) return 0;
	int tile = level.fg[(room - 1) * 30 + row * 10 + col] & 31;
	return tile < COUNT(tile_table) && (tile == tiles_11_loose ||
	       tile_table[tile].base_id || visual_wall(room, col, row));
}

void sands_dungeon_floor_removed(int room, int tilepos) {
	if (!sands_is_dungeon_scene() || room < 1 || room > 24 || tilepos < 0 || tilepos >= 30) return;
	int row = tilepos / 10 + 1, col = tilepos % 10;
	if (row == 3) { room = level.roomlinks[room - 1].down; row = 0; }
	if (room != drawn_room) return;
	/* Removing the cap exposes the recess in the row BELOW the old tile.
	 * Recompose its cosmetic backing using the existing buffered redraw;
	 * slab physics, map updates and animation timing remain with the caller. */
	if (flanked_recess(room, col, row)) need_full_redraw = 1;
}

static void close_platform_recesses(void) {
	SDL_Surface* backing = load_image_from_pak("SANDART", 4);
	if (!backing) return;
	for (int row = 0; row < 3; ++row) for (int col = 0; col < 10; ++col) {
		if (!flanked_recess(drawn_room, col, row) ||
		    !platform_cap(drawn_room, col, row - 1)) continue;
		SDL_Rect dest = {col * 64 + 50, row * 126, 14, 126};
		SDL_BlitSurface(backing, NULL, dungeon_backdrop, &dest);
	}
	SDL_FreeSurface(backing);
}

static int nearest_cage_torch(int cx,int cy,int* tx,int* ty) {
	SDL_Surface* flame=get_image(id_chtab_1_flameswordpotion,0);
	short ox,oy;
	if(!flame || !get_native_image_origin(flame,&ox,&oy))return 0;
	/* Same original SHPD centres as the wall glow, including the visible
	 * last torch in the left room. All coordinates are physical pixels. */
	int fx=2*(32+8)-ox+flame->w/2,fy=2*(63-4-40)-oy+flame->h/2;
	int nearest=0x7fffffff,found=0,left=level.roomlinks[drawn_room-1].left;
	for(int row=0;row<3;++row)for(int col=-1;col<10;++col) {
		int room=col<0?left:drawn_room;
		if(room<1 || room>24)continue;
		int tile=level.fg[(room-1)*30+row*10+(col<0?9:col)]&31;
		if(tile!=tiles_19_torch && tile!=tiles_30_torch_with_debris)continue;
		int x=col*64+fx,y=row*126+fy,dx=x-cx,dy=y-cy,distance=dx*dx+dy*dy;
		if(distance<nearest) { nearest=distance;*tx=x;*ty=y;found=1; }
	}
	return found;
}

static SDL_Surface* light_background_cage(SDL_Surface* source,int x,int y) {
	int tx,ty,cx=x+source->w/2,cy=y+55;
	if(!nearest_cage_torch(cx,cy,&tx,&ty))return NULL;
	SDL_Surface* lit=SDL_ConvertSurfaceFormat(source,SDL_PIXELFORMAT_ARGB8888,0);
	if(!lit)return NULL;
	if(SDL_LockSurface(lit)!=0) { SDL_FreeSurface(lit);return NULL; }
	float dx=tx-cx,dy=ty-cy,distance=sqrtf(dx*dx+dy*dy);
	float lx=dx/MAX(1.0f,distance),ly=dy/MAX(1.0f,distance);
	float strength=1.0f/(1.0f+distance/240.0f);
	for(int yy=0;yy<lit->h;++yy) {
		Uint32* pixels=(Uint32*)((byte*)lit->pixels+yy*lit->pitch);
		for(int xx=0;xx<lit->w;++xx) {
			Uint32 p=pixels[xx];if(!(p>>24))continue;
			/* The cage is cylindrical with a domed roof and lower rim.
			 * Neutral painted detail stays registered; no pose is mirrored.
			 * Facing surfaces catch warm edge sheen, opposite sides dim. */
			float nx=MAX(-1.0f,MIN(1.0f,(xx-(lit->w-1)*.5f)/20.0f));
			float ny=yy<42 ? -MIN(1.0f,(42-yy)/18.0f) : yy>=83 ? MIN(.6f,(yy-83)/12.0f) : 0;
			float facing=MAX(-1.0f,MIN(1.0f,nx*lx+ny*ly));
			float bright=MAX(0.0f,facing)*strength,shade=MAX(0.0f,-facing)*strength;
			float gain=1.0f+.08f*bright-.35f*shade;
			int r=MIN(255,(int)(((p>>16)&255)*gain+80*bright));
			int g=MIN(255,(int)(((p>>8)&255)*gain+51*bright));
			int b=MIN(255,(int)((p&255)*gain+16*bright));
			pixels[xx]=(p&0xff000000u)|(r<<16)|(g<<8)|b;
		}
	}
	SDL_UnlockSurface(lit);SDL_SetSurfaceBlendMode(lit,SDL_BLENDMODE_BLEND);
	return lit;
}

static void hang_background_cages(void) {
	/* Sparse, stable scenery. All positions/sizes here are640x400 physical
	 * pixels, not actor X280 or320x200 logical coordinates. No gameplay RNG.
	 * Chains start offscreen at row0, or under permanent masonry above.
	 * Loose floors/plates never serve as suspension points. */
	Uint32 room_hash=wall_block_hash(37,53);
	if ((room_hash&1) && drawn_room!=level.start_room) return;
	/* Keep the first stable placement, but never add a second cage. */
	int positions[1][2],count=0,wanted=1;
	for(int choice=0;choice<wanted;++choice) {
		Uint32 best=0xffffffffu;int best_row=-1,best_col=-1;
		for(int row=0;row<3;++row) for(int col=1;col<9;++col) {
			int tile=level.fg[(drawn_room-1)*30+row*10+col]&31;
			if (tile!=tiles_0_empty && tile!=tiles_1_floor && tile!=tiles_11_loose &&
			    tile!=tiles_14_debris && tile!=tiles_15_opener && tile!=tiles_6_closer && tile!=tiles_5_stuck &&
			    tile!=tiles_10_potion && tile!=tiles_22_sword && tile!=tiles_21_skeleton &&
			    tile!=tiles_13_mirror && tile!=tiles_2_spike) continue;
			/* Pickups and their spent floor are equivalent: scenery cannot
			 * move when a bottle/sword is collected or a skeleton wakes. */
			if (visual_wall(drawn_room,col,row) || visual_wall(drawn_room,col-1,row) ||
			    (row && !visual_wall(drawn_room,col,row-1))) continue;
			int left_tile=level.fg[(drawn_room-1)*30+row*10+col-1]&31;
			if (left_tile==tiles_19_torch || left_tile==tiles_30_torch_with_debris) continue;
			if (count && positions[0][0]==row && abs(positions[0][1]-col)<3) continue;
			Uint32 score=wall_block_hash(row+41,col+61);
			if(score<best) { best=score;best_row=row;best_col=col; }
		}
		if(best_row<0) break;
		positions[count][0]=best_row;positions[count++][1]=best_col;
		SDL_Surface* cage=load_image_from_pak("SANDART",8+((room_hash>>choice)&1));
		if(!cage) continue;
		if(SDL_ISPIXELFORMAT_INDEXED(cage->format->format)) SDL_SetColorKey(cage,SDL_TRUE,0);
		SDL_Rect dest={best_col*64+3,best_row*126,58,90};
		SDL_Surface* lit=light_background_cage(cage,dest.x,dest.y);
		if(lit) { SDL_FreeSurface(cage);cage=lit; }
		SDL_BlitSurface(cage,NULL,dungeon_backdrop,&dest);
		SDL_FreeSurface(cage);
	}
}

static void prepare_lower_wall_bridge(void) {
	/* Three63-logical-pixel rows occupy378 physical pixels; gameplay/HUD
	 * meet at384. Continue solid stone through only these six presentation
	 * pixels, without changing native SHPD art, anchors or playable geometry. */
	SDL_Surface* front = get_image(id_chtab_7_environmentwall, 3);
	SDL_Surface* side = get_image(id_chtab_7_environmentwall, 0);
	SDL_Surface* backing = load_image_from_pak("SANDART", 4);
	if (!front || !side) { SDL_FreeSurface(backing); return; }
	dungeon_lower_bridge = SDL_CreateRGBSurfaceWithFormat(0,640,6,32,SDL_PIXELFORMAT_ARGB8888);
	if (!dungeon_lower_bridge) { SDL_FreeSurface(backing); return; }
	SDL_FillRect(dungeon_lower_bridge,NULL,0);
	for (int col=0;col<10;++col) {
		int is_front = visual_wall(drawn_room,col,2);
		int left = col ? drawn_room : level.roomlinks[drawn_room-1].left;
		SDL_Surface* source = is_front ? front : visual_wall(left,col ? col-1 : 9,2) ? side : NULL;
		if (source) {
			if (SDL_ISPIXELFORMAT_INDEXED(source->format->format)) SDL_SetColorKey(source,SDL_TRUE,0);
			SDL_Rect src={0,0,source->w,6}, dest={col*64,0,source->w,6};
			SDL_BlitSurface(source,&src,dungeon_lower_bridge,&dest);
		}
		if (is_front) {
			for(int y=0;y<6;++y) {
				Uint32* output=(Uint32*)((byte*)dungeon_lower_bridge->pixels+y*dungeon_lower_bridge->pitch);
				for(int x=col*64;x<(col+1)*64;++x) output[x]=shade_wall_block(output[x],x,378+y);
			}
		} else if (backing && flanked_recess(drawn_room,col,2) && platform_cap(drawn_room,col,1)) {
			SDL_Rect src={0,0,14,6}, dest={col*64+50,0,14,6};
			SDL_BlitSurface(backing,&src,dungeon_lower_bridge,&dest);
		}
	}
	SDL_FreeSurface(backing); mark_native_resolution_image(dungeon_lower_bridge);
}

void sands_draw_dungeon_lower_bridge(void) {
	if (dungeon_lower_bridge) draw_native_image_physical(dungeon_lower_bridge,0,378);
}

static void add_floor_reflection(int cx, int row) {
	if (!floor_light) floor_light = calloc(640 * 384, sizeof(*floor_light));
	if (!floor_light) return;
	int cy = row * 126 + 112;
	for (int y = MAX(0, cy - 24); y < MIN(384, cy + 24); ++y)
		for (int x = MAX(0, cx - 104); x < MIN(640, cx + 104); ++x) {
			float dx = (x - cx) / 104.0f, dy = (y - cy) / 24.0f;
			float s = 1.0f - dx * dx - dy * dy;
			if (s <= 0) continue;
			s *= s;
			Uint32 p = floor_light[y * 640 + x];
			int r = MIN(255, (int)(p >> 16) + (int)(38 * s));
			int g = MIN(255, (int)((p >> 8) & 255) + (int)(26 * s));
			int b = MIN(255, (int)(p & 255) + (int)(9 * s));
			floor_light[y * 640 + x] = (r << 16) | (g << 8) | b;
		}
}

bool sands_is_dungeon_scene(void) {
	return uses_sands_time() && !is_cutscene && current_level >= 0 &&
	       current_level < COUNT(custom->tbl_level_type) && !custom->tbl_level_type[current_level];
}

void sands_end_dungeon_pass(void) {
	sands_end_palace_pass();
	SDL_FreeSurface(dungeon_backdrop); dungeon_backdrop = NULL;
	SDL_FreeSurface(dungeon_trim); dungeon_trim = NULL;
	SDL_FreeSurface(dungeon_lower_bridge); dungeon_lower_bridge = NULL;
	free(wall_stones); wall_stones=NULL;
	free(flame_opacity);flame_opacity=NULL;
	free(floor_light); floor_light = NULL;
	SDL_FreeSurface(gate_stone);gate_stone=NULL;
	for(int i=0;i<COUNT(gate_posts);++i) {
		free(gate_posts[i]);gate_posts[i]=NULL;
		gate_post_sizes[i]=gate_posts_loaded[i]=0;
	}
	for (int i = 0; i < COUNT(floor_masks); ++i) {
		free(floor_masks[i]); floor_masks[i] = NULL;
		floor_mask_sizes[i] = floor_mask_loaded[i] = 0;
	}
}

void sands_begin_dungeon_pass(void) {
	sands_end_dungeon_pass();
	sands_begin_palace_pass();
	if (!sands_is_dungeon_scene()) return;
	SDL_Surface* source = load_image_from_pak("SANDART", 2);
	if (!source) return;
	dungeon_backdrop = SDL_ConvertSurfaceFormat(source, SDL_PIXELFORMAT_ARGB8888, 0);
	SDL_FreeSurface(source);
	if (!dungeon_backdrop) return;
	SDL_SetSurfaceBlendMode(dungeon_backdrop, SDL_BLENDMODE_NONE);
	dungeon_trim = load_image_from_pak("SANDART", 3);
	source=load_image_from_pak("SANDART",7);
	if(source) { gate_stone=SDL_ConvertSurfaceFormat(source,SDL_PIXELFORMAT_ARGB8888,0);SDL_FreeSurface(source); }
	/* Static warm pools belong behind actual torches, not random positions.
	 * Their presence depends only on map tile type; animation/RNG are untouched. */
	if (drawn_room < 1 || drawn_room > 24) return;
	int wall_mask_size=0;
	wall_stones=load_data_from_pak("SANDART",6,"msk",&wall_mask_size);
	if(wall_mask_size!=64*126) { free(wall_stones);wall_stones=NULL; }
	int flame_mask_size=0;
	flame_opacity=load_data_from_pak("PRINCE",151,"fal",&flame_mask_size);
	if(flame_mask_size!=31*36*9) { free(flame_opacity);flame_opacity=NULL; }
	hang_background_cages();
	close_platform_recesses();
	prepare_lower_wall_bridge();
	/* mac_draw_left_animated draws a torch in the NEXT cell, at logical
	 * dx8/y=63-4-40, then subtracts the flame's physical SHPD origin.
	 * Center the light on that image, not the owning map cell's center.
	 * Frame zero gives a stable center without advancing torch animation. */
	SDL_Surface* flame = get_image(id_chtab_1_flameswordpotion, 0);
	short ox, oy;
	if (!flame || !get_native_image_origin(flame, &ox, &oy)) return;
	int flame_x = 2 * (32 + 8) - ox + flame->w / 2;
	int flame_y = 2 * (63 - 4 - 40) - oy + flame->h / 2;
	int left_room = level.roomlinks[drawn_room - 1].left;
	if (SDL_LockSurface(dungeon_backdrop) != 0) return;
	for (int row = 0; row < 3; ++row) for (int col = -1; col < 10; ++col) {
		/* The left room's final torch visibly protrudes into this room too. */
		int room = col < 0 ? left_room : drawn_room;
		if (room < 1 || room > 24) continue;
		int pos = row * 10 + (col < 0 ? 9 : col);
		int tile = level.fg[(room - 1) * 30 + pos] & 31;
		if (tile != tiles_19_torch && tile != tiles_30_torch_with_debris) continue;
		int cx = col * 64 + flame_x, cy = row * 126 + flame_y;
		add_floor_reflection(cx, row);
		for (int y = MAX(0, cy - 132); y < MIN(dungeon_backdrop->h, cy + 132); ++y) {
			Uint32* pixels = (Uint32*)((byte*)dungeon_backdrop->pixels + y * dungeon_backdrop->pitch);
			for (int x = MAX(0, cx - 150); x < MIN(dungeon_backdrop->w, cx + 150); ++x) {
				float dx = (x - cx) / 150.0f, dy = (y - cy) / 132.0f;
				float strength = 1.0f - dx * dx - dy * dy;
				if (strength <= 0) continue;
				strength *= strength;
				Uint32 p = pixels[x];
				int r = MIN(255, (int)((p >> 16) & 255) + (int)(72 * strength));
				int g = MIN(255, (int)((p >> 8) & 255) + (int)(43 * strength));
				int b = MIN(255, (int)(p & 255) + (int)(9 * strength));
				pixels[x] = 0xFF000000u | (r << 16) | (g << 8) | b;
			}
		}
	}
	SDL_UnlockSurface(dungeon_backdrop);
}

bool sands_draw_dungeon_wall(SDL_Surface* image, int x, int y, int blit) {
	if (!dungeon_backdrop || !image || blit == blitters_9_black || blit == blitters_3_xor) return false;
	if (SDL_ISPIXELFORMAT_INDEXED(image->format->format)) SDL_SetColorKey(image, SDL_TRUE, 0);
	SDL_Surface* stone = SDL_ConvertSurfaceFormat(image, SDL_PIXELFORMAT_ARGB8888, 0);
	if (!stone) return false;
	if (SDL_LockSurface(stone) != 0) { SDL_FreeSurface(stone); return false; }
	for (int yy = MAX(0, -y); yy < MIN(image->h, 384-y); ++yy) {
		Uint32* output = (Uint32*)((byte*)stone->pixels + yy * stone->pitch);
		for (int xx = MAX(0, -x); xx < MIN(image->w, 640-x); ++xx) {
			output[xx] = shade_wall_block(output[xx],x+xx,y+yy);
		}
	}
	SDL_UnlockSurface(stone); mark_native_resolution_image(stone);
	draw_native_image_physical(stone, x, y); SDL_FreeSurface(stone);
	return true;
}

bool sands_draw_dungeon_floor(SDL_Surface* image, int rid, int x, int y, int blit) {
	if (!dungeon_backdrop) return sands_draw_palace_floor(image,rid,x,y,blit);
	if (!dungeon_backdrop || !image || rid < 201 || rid > 370 ||
	    blit == blitters_9_black || blit == blitters_3_xor) return false;
	/* The raised opener uses res242 two physical pixels above its ordinary
	 * floor registration. Retain that native pose, but give its underside a
	 * two-pixel stone lip so the distant wall cannot show through. */
	int plate_support=0;
	if(rid==242 && drawn_room>=1 && drawn_room<=24 && x%64==0 && y>=92 && ((y-92)%126)==0) {
		int col=x/64-1,row=(y-92)/126,room=drawn_room;
		if(col<0) { room=level.roomlinks[room-1].left;col=9; }
		plate_support=room>=1 && room<=24 && col<=9 && row<3 &&
		              (level.fg[(room-1)*30+row*10+col]&31)==tiles_15_opener;
	}
	const byte* posts=NULL;
	if(gate_stone && rid>=246 && rid<=268) {
		int g=rid-246;
		if(!gate_posts_loaded[g]) {
			gate_posts_loaded[g]=1;
			gate_posts[g]=load_data_from_pak("VDUNGEON",rid,"gpm",&gate_post_sizes[g]);
		}
		if(gate_post_sizes[g]==image->w*image->h)posts=gate_posts[g];
	}
	if(!floor_light && !plate_support && !posts) return false;
	int i = rid - 201;
	if (!floor_mask_loaded[i]) {
		floor_mask_loaded[i] = 1;
		floor_masks[i] = load_data_from_pak("VDUNGEON", rid, "shn", &floor_mask_sizes[i]);
	}
	const byte* mask = floor_mask_sizes[i]==image->w*image->h ? floor_masks[i] : NULL;
	if (!mask && !plate_support && !posts) return false;
	if (SDL_ISPIXELFORMAT_INDEXED(image->format->format)) SDL_SetColorKey(image, SDL_TRUE, 0);
	SDL_Surface* lit = SDL_ConvertSurfaceFormat(image, SDL_PIXELFORMAT_ARGB8888, 0);
	if (!lit) return false;
	if(plate_support) {
		SDL_Surface* supported=SDL_CreateRGBSurfaceWithFormat(0,image->w,image->h+2,32,SDL_PIXELFORMAT_ARGB8888);
		if(supported) {
			SDL_FillRect(supported,NULL,0); SDL_SetSurfaceBlendMode(lit,SDL_BLENDMODE_NONE);
			SDL_BlitSurface(lit,NULL,supported,NULL);
			for(int xx=0;xx<MIN(50,image->w);++xx) for(int yy=image->h-1;yy>=0;--yy) {
				Uint32 p=*(Uint32*)((byte*)lit->pixels+yy*lit->pitch+xx*4);
				if(!(p>>24)) continue;
				for(int dy=1;dy<=2;++dy) *(Uint32*)((byte*)supported->pixels+(yy+dy)*supported->pitch+xx*4)=p;
				break;
			}
			SDL_FreeSurface(lit);lit=supported;
		}
	}
	if (SDL_LockSurface(lit) != 0) { SDL_FreeSurface(lit); return false; }
	for (int yy = MAX(0, -y); yy < MIN(image->h, 384 - y); ++yy) {
		Uint32* output = (Uint32*)((byte*)lit->pixels + yy * lit->pitch);
		for (int xx = MAX(0, -x); xx < MIN(image->w, 640 - x); ++xx) {
			int post=posts?posts[yy*image->w+xx]:0;
			if(post>0 && post<=gate_stone->w && (output[xx]>>24)) {
				/* Even baked post strips in moving gate pieces use fixed
				 * room coordinates. Grille pixels and alpha stay native. */
				int v=(y+yy)%gate_stone->h;
				Uint32 c=*((Uint32*)((byte*)gate_stone->pixels+v*gate_stone->pitch)+post-1);
				output[xx]=(output[xx]&0xff000000u)|(c&0xffffffu);continue;
			}
			int a = mask ? mask[yy * image->w + xx] : 0;
			Uint32 light = floor_light ? floor_light[(y + yy) * 640 + x + xx] : 0, p = output[xx];
			if (!a || !light || !(p >> 24)) continue;
			int r = MIN(255, (int)((p >> 16) & 255) + (int)(light >> 16) * a / 255);
			int g = MIN(255, (int)((p >> 8) & 255) + (int)((light >> 8) & 255) * a / 255);
			int b = MIN(255, (int)(p & 255) + (int)(light & 255) * a / 255);
			output[xx] = (p & 0xFF000000u) | (r << 16) | (g << 8) | b;
		}
	}
	SDL_UnlockSurface(lit);
	SDL_SetSurfaceBlendMode(lit, SDL_BLENDMODE_BLEND);
	mark_native_resolution_image(lit);
	draw_native_image_physical(lit, x, y);
	SDL_FreeSurface(lit);
	return true;
}

bool sands_dungeon_backdrop_ready(void) { return dungeon_backdrop != NULL; }

Uint32 sands_dungeon_backdrop_pixel(int x, int y) {
	if (!dungeon_backdrop || x < 0 || y < 0 || x >= dungeon_backdrop->w || y >= dungeon_backdrop->h) return 0;
	return *(Uint32*)((byte*)dungeon_backdrop->pixels + y * dungeon_backdrop->pitch + x * 4) & 0xFFFFFF;
}

bool sands_draw_dungeon_flame(SDL_Surface* image, int rid, int x, int y) {
	if (!dungeon_backdrop) return sands_draw_palace_flame(image,rid,x,y);
	if (!image) return false;
	SDL_Surface* flame = SDL_ConvertSurfaceFormat(image, SDL_PIXELFORMAT_ARGB8888, 0);
	if (!flame) return false;
	if (SDL_LockSurface(flame) != 0) { SDL_FreeSurface(flame); return false; }
	/* Native flame frames carry an opaque black matte that also clears the
	 * previous animation pose. Restore the registered backdrop through that
	 * matte; making it transparent would leave old fire pixels behind. */
	const byte* opacity=flame_opacity && rid>=151 && rid<=159 && image->w==31 && image->h==36 ?
	                    flame_opacity+(rid-151)*31*36 : NULL;
	for (int yy = 0; yy < flame->h; ++yy) {
		Uint32* pixels = (Uint32*)((byte*)flame->pixels + yy * flame->pitch);
		for (int xx = 0; xx < flame->w; ++xx) {
			Uint32 background=sands_dungeon_backdrop_pixel(x+xx,y+yy),p=pixels[xx];
			if(opacity) {
				/* Asset RGB is premultiplied. Refill the clearing matte and
				 * blend translucent edges against the actual lit rear wall,
				 * without a black fringe or stale preceding flame pixels. */
				int a=opacity[yy*31+xx];
				int r=MIN(255,((p>>16)&255)+((background>>16)&255)*(255-a)/255);
				int g=MIN(255,((p>>8)&255)+((background>>8)&255)*(255-a)/255);
				int b=MIN(255,(p&255)+(background&255)*(255-a)/255);
				pixels[xx]=(p&0xff000000u)|(r<<16)|(g<<8)|b;
			} else if (!(p & 0xffffffu)) pixels[xx]=(p&0xff000000u)|background;
		}
	}
	SDL_UnlockSurface(flame);
	mark_native_resolution_image(flame);
	draw_native_image_physical(flame, x, y);
	SDL_FreeSurface(flame);
	return true;
}

bool sands_draw_dungeon_backdrop(const rect_type* rect) {
	if (!dungeon_backdrop) return sands_draw_palace_backdrop(rect);
	SDL_Rect wanted = {rect->left * 2, rect->top * 2, (rect->right - rect->left) * 2, (rect->bottom - rect->top) * 2};
	SDL_Rect bounds = {0, 0, dungeon_backdrop->w, MIN(384, dungeon_backdrop->h)}, src;
	if (SDL_IntersectRect(&wanted, &bounds, &src)) {
		SDL_Rect dest = src;
		SDL_BlitSurface(dungeon_backdrop, &src, current_target_surface, &dest);
	}
	return true;
}

static int visual_wall(int room, int col, int row) {
	if (room < 1 || room > 24 || col < 0 || col > 9 || row < 0 || row > 2) return 0;
	int pos = (room - 1) * 30 + row * 10 + col;
	int tile = level.fg[pos] & 31, mod = level.bg[pos];
	if (tile == tiles_20_wall) return ((mod >> 4) & 7) != 4 && ((mod >> 4) & 7) != 6;
#ifdef USE_FAKE_TILES
	return (tile == tiles_0_empty || tile == tiles_1_floor) && (mod == 5 || mod == 13 || (mod >= 50 && mod <= 53));
#else
	return 0;
#endif
}

void sands_draw_dungeon_frieze(int x, int y) {
	if (!dungeon_trim || x < 0 || x >= 640 || y < 0) return;
	int col = x / 64, row = y / 126;
	if (row > 2 || (row == 0 && !room_A)) return;
	if (visual_wall(row ? drawn_room : room_A, col, row ? row - 1 : 2)) return;
	SDL_Rect src = {x % dungeon_trim->w, 0, 64, MIN(14, dungeon_trim->h)};
	SDL_Rect dest = {x, y, src.w, src.h};
	SDL_BlitSurface(dungeon_trim, &src, current_target_surface, &dest);
}

void sands_draw_dungeon_side_frieze(SDL_Surface* image, int x, int y, int corner) {
	if (!dungeon_trim || !image || x < 0 || x >= 640 || y < 0) return;
	/* Side art is anchored in the cell to the RIGHT of its wall. The small
	 * below-left corner belongs to the wall one row below its drawing cell. */
	int col = x / 64 - 1, room = drawn_room;
	int row = (y + (corner ? 24 : 0)) / 126;
	if (col < 0) { room = room_L; col = 9; }
	if (room < 1 || room > 24 || row < 0 || row > 2) return;
	int above = row ? room : level.roomlinks[room - 1].up;
	if (!above || visual_wall(above, col, row ? row - 1 : 2)) return;
	SDL_Surface* mask = SDL_ConvertSurfaceFormat(image, SDL_PIXELFORMAT_ARGB8888, 0);
	SDL_Surface* trim = SDL_ConvertSurfaceFormat(dungeon_trim, SDL_PIXELFORMAT_ARGB8888, 0);
	SDL_Surface* overlay = SDL_CreateRGBSurfaceWithFormat(0, image->w, image->h, 32, SDL_PIXELFORMAT_ARGB8888);
	if (!mask || !trim || !overlay) {
		SDL_FreeSurface(mask); SDL_FreeSurface(trim); SDL_FreeSurface(overlay); return;
	}
	SDL_FillRect(overlay, NULL, 0);
	for (int yy = 0; yy < image->h; ++yy) {
		const Uint32* alpha = (const Uint32*)((byte*)mask->pixels + yy * mask->pitch);
		Uint32* output = (Uint32*)((byte*)overlay->pixels + yy * overlay->pitch);
		for (int xx = 0; xx < image->w; ++xx) {
			int v = y + yy - row * 126 + xx / 2;
			if (!(alpha[xx] >> 24) || v < 0 || v >= trim->h) continue;
			int u = (xx * 64 / image->w) % trim->w;
			Uint32 p = *(Uint32*)((byte*)trim->pixels + v * trim->pitch + u * 4);
			int r = ((p >> 16) & 255) * 65 / 100;
			int g = ((p >> 8) & 255) * 65 / 100;
			int b = (p & 255) * 65 / 100;
			output[xx] = 0xFF000000u | (r << 16) | (g << 8) | b;
		}
	}
	mark_native_resolution_image(overlay);
	draw_native_image_physical(overlay, x, y);
	SDL_FreeSurface(mask); SDL_FreeSurface(trim); SDL_FreeSurface(overlay);
}
