/* Sandstone Arcades: optional rear architecture and local torch light.
 * Physical 640x384 pixels only. No map, actor X280, sequence or RNG changes. */
#include "common.h"
#include "pak.h"

static SDL_Surface* palace_backdrop;
// Keep only the placements after the temporary backdrop is released.
static SDL_Rect window_rects[2];
static int window_count, window_level, window_room;

int sands_palace_windows(const SDL_Rect **windows) {
	*windows=window_rects;
	return window_level==current_level && window_room==drawn_room ? window_count : 0;
}
static byte* palace_flame_opacity;
static SDL_Surface* palace_flames[9];
static byte* palace_rear_masks[170];
static byte palace_rear_loaded[170];
static Uint32* palace_light;
static byte* palace_floor_masks[170];
static byte palace_floor_loaded[170];
static SDL_Surface* palace_gate_stone;
static byte* palace_gate_posts[23];
static byte palace_gate_posts_loaded[23];
static SDL_Surface* palace_wall_accent;
static SDL_Rect palace_wall_accent_rect;

bool sands_is_palace_scene(void) {
	return uses_sands_time() && !is_cutscene && current_level > 0 &&
	       current_level < COUNT(custom->tbl_level_type) && custom->tbl_level_type[current_level];
}

void sands_end_palace_pass(void) {
	SDL_FreeSurface(palace_backdrop); palace_backdrop = NULL;
	free(palace_flame_opacity); palace_flame_opacity = NULL;
	for (int i=0;i<COUNT(palace_flames);++i) {
		SDL_FreeSurface(palace_flames[i]); palace_flames[i]=NULL;
	}
	free(palace_light); palace_light = NULL;
	SDL_FreeSurface(palace_gate_stone); palace_gate_stone = NULL;
	SDL_FreeSurface(palace_wall_accent); palace_wall_accent = NULL;
	palace_wall_accent_rect=(SDL_Rect){0,0,0,0};
	for (int i=0; i<COUNT(palace_gate_posts); ++i) {
		free(palace_gate_posts[i]); palace_gate_posts[i]=NULL;
		palace_gate_posts_loaded[i]=0;
	}
	for (int i=0; i<COUNT(palace_floor_masks); ++i) {
		free(palace_floor_masks[i]); palace_floor_masks[i]=NULL;
		free(palace_rear_masks[i]); palace_rear_masks[i]=NULL;
		palace_rear_loaded[i]=0;
		palace_floor_loaded[i]=0;
	}
}

/* Approved rear-wall decorations. All coordinates are physical 640x384;
 * never actor X280 or 320x200 logical gameplay coordinates. */
extern const piece tile_table[31];
static SDL_Rect palace_decor_forbidden[256];
static int palace_decor_forbidden_count;
static void palace_decor_reserve(int x,int y,int w,int h,int pad) {
    if(palace_decor_forbidden_count>=COUNT(palace_decor_forbidden))return;
    palace_decor_forbidden[palace_decor_forbidden_count++]=(SDL_Rect){x-pad,y-pad,w+2*pad,h+2*pad};
}
static int palace_decor_tile_at(int room,int col,int row) {
    if(room<1 || room>24 || col<0 || col>9 || row<0 || row>2)return 0;
    return level.fg[(room-1)*30+row*10+col]&31;
}
static int palace_decor_free(SDL_Rect r) {
    if(r.x<8 || r.y<8 || r.x+r.w>632 || r.y+r.h>378)return 0;
    for(int i=0;i<palace_decor_forbidden_count;++i)
        if(SDL_HasIntersection(&r,&palace_decor_forbidden[i]))return 0;
    return 1;
}
static int palace_decor_place(SDL_Surface* sprite,int x,int y) {
    if(!sprite)return 0;
    SDL_Rect r={x,y,sprite->w,sprite->h};
    if(!palace_decor_free(r))return 0;
    if(SDL_ISPIXELFORMAT_INDEXED(sprite->format->format))SDL_SetColorKey(sprite,SDL_TRUE,0);
    SDL_Rect dest=r;
    SDL_BlitSurface(sprite,NULL,palace_backdrop,&dest);
    palace_decor_reserve(x,y,r.w,r.h,10);
    return 1;
}
static void palace_decor_attach_wall_decor(void) {
    if(!palace_backdrop || drawn_room<1 || drawn_room>24)return;
    palace_decor_forbidden_count=0;
    int left=level.roomlinks[drawn_room-1].left;
    for(int row=0;row<3;++row)for(int col=-1;col<10;++col) {
        int room=col<0?left:drawn_room,c=col<0?9:col;
        if(room<1 || room>24)continue;
        int tile=palace_decor_tile_at(room,c,row),x=col*64,y=row*126;
        int mod=level.bg[(room-1)*30+row*10+c];
        /* Never choose decoration slots using changing animation modifiers.
         * Fake-wall identity is stable; plates/loose floors keep one floor band. */
        int wall=tile==tiles_20_wall || ((tile==0 || tile==1) &&
                 (mod==5 || mod==13 || (mod>=50 && mod<=53)));
        if(wall)palace_decor_reserve(x,y,64,126,4);
        if(tile<COUNT(tile_table) && (tile_table[tile].base_id || tile==tiles_11_loose || tile==tiles_17_level_door_right))
            palace_decor_reserve(x,y+94,114,32,4);
        if(tile==tiles_16_level_door_left) {
            /* The full native lintel/panel/jamb envelope, including its40px
             * overhang into the preceding row. Keep12px of bare wall around it. */
            palace_decor_reserve(x+63,y-40,129,134,12);
        }
        if(tile==tiles_19_torch || tile==tiles_30_torch_with_debris) {
            /* Original palace flame centre x97 and holder reaching y70.
             * Protect every flame pose AND holder with a visible bare-wall gap. */
            palace_decor_reserve(x+82,y,31,70,12);
        }
        if(tile==tiles_3_pillar) {
            palace_decor_reserve(x+25,y,20,118,8);
            palace_decor_reserve(x+71,y,17,99,8);
        }
        if(tile==tiles_4_gate || tile==tiles_7_doortop_with_floor || tile==tiles_12_doortop)
            palace_decor_reserve(x+64,y-4,64,130,8);
        if(tile==tiles_8_bigpillar_bottom || tile==tiles_9_bigpillar_top ||
           tile==tiles_13_mirror || tile==tiles_18_chomper || tile>=tiles_26_lattice_down)
            palace_decor_reserve(x,y,64,126,6);
    }
    SDL_Surface* window=load_image_from_pak("SANDART",11);
    SDL_Surface* blue=load_image_from_pak("SANDART",12);
    SDL_Surface* burgundy=load_image_from_pak("SANDART",13);
    const int windows[]={272,464,80,368,176,560,16};
    for(int i=0;i<COUNT(windows) && window_count<COUNT(window_rects);++i)
        if(palace_decor_place(window,windows[i],22))
            window_rects[window_count++]=(SDL_Rect){windows[i],22,window->w,window->h};
    const int rugs[]={73,80,448,528,176,336,16,240,560};
    for(int row=0;row<3;++row) {
        int placed=0;
        for(int i=0;i<COUNT(rugs) && !placed;++i)
            placed=palace_decor_place(blue,rugs[i],row*126+22);
        if(placed)break;
    }
    const int other_rugs[]={448,80,528,176,336,16,240,560};
    for(int row=1;row<3;++row) {
        int placed=0;
        for(int i=0;i<COUNT(other_rugs) && !placed;++i)
            placed=palace_decor_place(burgundy,other_rugs[i],row*126+8);
        if(placed)break;
    }
    SDL_FreeSurface(window);SDL_FreeSurface(blue);SDL_FreeSurface(burgundy);
}

/* A private spatial hash provides stable sparse variety without gameplay RNG.
 * At most one complete192px accent in one eighth of eligible rooms. Real
 * solid-wall runs only: no floors, fake/disappearing walls or side sprites. */
static Uint32 palace_wall_hash(Uint32 value) {
	value ^= value>>16; value *= 0x7feb352du;
	value ^= value>>15; value *= 0x846ca68bu;
	return value^(value>>16);
}

static void palace_choose_wall_accent(void) {
	if (drawn_room<1 || drawn_room>24) return;
	Uint32 seed=palace_wall_hash((Uint32)current_level*65537u+(Uint32)drawn_room);
	if ((seed&7u)!=0) return;
	Uint32 best=0xffffffffu;
	for (int row=0;row<3;++row) for (int col=0;col<=7;++col) {
		if (palace_decor_tile_at(drawn_room,col,row)!=tiles_20_wall ||
		    palace_decor_tile_at(drawn_room,col+1,row)!=tiles_20_wall ||
		    palace_decor_tile_at(drawn_room,col+2,row)!=tiles_20_wall) continue;
		Uint32 score=palace_wall_hash(seed+(Uint32)(row*10+col+1)*31337u);
		if (score<best) {
			best=score;
			palace_wall_accent_rect=(SDL_Rect){col*64,row*126+22,192,102};
		}
	}
	if (palace_wall_accent_rect.w) palace_wall_accent=load_image_from_pak("SANDART",15);
}

/* Called exclusively by native front-facing RGB wall-fill entries. Slanted
 * wall361/362 sprites never enter here and always use plain projected stone. */
void sands_draw_palace_wall_accent(int x,int y,int w,int h) {
	if (!palace_wall_accent) return;
	SDL_Rect requested={x,y,w,h},overlap,saved,clip;
	if (!SDL_IntersectRect(&requested,&palace_wall_accent_rect,&overlap)) return;
	SDL_GetClipRect(current_target_surface,&saved);
	if (!SDL_IntersectRect(&saved,&overlap,&clip)) return;
	SDL_SetClipRect(current_target_surface,&clip);
	draw_native_image_physical(palace_wall_accent,palace_wall_accent_rect.x,palace_wall_accent_rect.y);
	SDL_SetClipRect(current_target_surface,&saved);
}

void sands_begin_palace_pass(void) {
	window_count=0;
	window_level=current_level;
	window_room=drawn_room;
	sands_end_palace_pass();
	if (!sands_is_palace_scene()) return;
	SDL_Surface* source=load_image_from_pak("SANDART",10);
	if (!source) return;
	palace_backdrop=SDL_ConvertSurfaceFormat(source,SDL_PIXELFORMAT_ARGB8888,0);
	SDL_FreeSurface(source);
	if (!palace_backdrop) return;
	SDL_SetSurfaceBlendMode(palace_backdrop,SDL_BLENDMODE_NONE);
	palace_decor_attach_wall_decor();
	palace_choose_wall_accent();
	source=load_image_from_pak("SANDART",14);
	if (source) {
		palace_gate_stone=SDL_ConvertSurfaceFormat(source,SDL_PIXELFORMAT_ARGB8888,0);
		SDL_FreeSurface(source);
	}
	int size=0;
	palace_flame_opacity=load_data_from_pak("PALFLAME",151,"fal",&size);
	bool private_flames=palace_flame_opacity && size==31*36*9;
	for (int i=0;i<COUNT(palace_flames) && private_flames;++i) {
		palace_flames[i]=load_image_from_pak("PALFLAME",151+i);
		private_flames=palace_flames[i] && palace_flames[i]->w==31 && palace_flames[i]->h==36;
	}
	if (!private_flames) {
		/* Older optional packs retain the shared cycle as a complete fallback,
		 * rather than combining one cycle's colours with another's opacity. */
		for (int i=0;i<COUNT(palace_flames);++i) {
			SDL_FreeSurface(palace_flames[i]); palace_flames[i]=NULL;
		}
		free(palace_flame_opacity);
		palace_flame_opacity=load_data_from_pak("PRINCE",151,"fal",&size);
	}
	if (size!=31*36*9) { free(palace_flame_opacity); palace_flame_opacity=NULL; }
	palace_light=calloc(640*384,sizeof(*palace_light));
	if (!palace_light || drawn_room<1 || drawn_room>24) return;
	SDL_Surface* flame=get_image(id_chtab_1_flameswordpotion,0);
	short ox,oy;
	if (!flame || !get_native_image_origin(flame,&ox,&oy)) return;
	/* Native palace torch anchor: next cell, dx9, floor-top -42.
	 * Use a fixed pose for the centre, without advancing animation/RNG. */
	int fx=2*(32+9)-ox+flame->w/2,fy=2*(63-4-42)-oy+flame->h/2;
	if (private_flames) {
		int left=31,right=0,top=36,bottom=0;
		for(int y=0;y<36;++y)for(int x=0;x<31;++x)
			if(palace_flame_opacity[y*31+x]>=32) {
				left=MIN(left,x);right=MAX(right,x);top=MIN(top,y);bottom=MAX(bottom,y);
			}
		if(right>=left && bottom>=top) {
			fx=2*(32+9)-ox+(left+right)/2;
			fy=2*(63-4-42)-oy+(top+bottom)/2;
		}
	}
	int left=level.roomlinks[drawn_room-1].left;
	for (int row=0;row<3;++row) for (int col=-1;col<10;++col) {
		int room=col<0?left:drawn_room;
		if (room<1 || room>24) continue;
		int tile=level.fg[(room-1)*30+row*10+(col<0?9:col)]&31;
		if (tile!=tiles_19_torch && tile!=tiles_30_torch_with_debris) continue;
		int cx=col*64+fx,cy=row*126+fy;
		for (int y=MAX(0,cy-132); y<MIN(384,cy+132); ++y)
			for (int x=MAX(0,cx-168); x<MIN(640,cx+168); ++x) {
				float dx=(x-cx)/168.0f,dy=(y-cy)/132.0f;
				float a=1-dx*dx-dy*dy;
				if (a<=0) continue;
				a*=a;
				float hx=(x-cx)/42.0f,hy=(y-cy)/48.0f;
				float core=MAX(0.0f,1-hx*hx-hy*hy);core*=core;
				Uint32* p=&palace_light[y*640+x];
				int r=MIN(96,(*p>>16)+(int)(52*a+24*core));
				int g=MIN(65,((*p>>8)&255)+(int)(36*a+20*core));
				int b=MIN(24,(*p&255)+(int)(10*a+7*core));
				*p=(r<<16)|(g<<8)|b;
			}
	}
	if (SDL_LockSurface(palace_backdrop)!=0) return;
	for (int y=0;y<MIN(384,palace_backdrop->h);++y) {
		Uint32* pixels=(Uint32*)((byte*)palace_backdrop->pixels+y*palace_backdrop->pitch);
		for (int x=0;x<MIN(640,palace_backdrop->w);++x) {
			Uint32 p=pixels[x],l=palace_light[y*640+x];
			pixels[x]=0xff000000u|(MIN(255,((p>>16)&255)+(l>>16))<<16)|
			          (MIN(255,((p>>8)&255)+((l>>8)&255))<<8)|MIN(255,(p&255)+(l&255));
		}
	}
	SDL_UnlockSurface(palace_backdrop);
}

bool sands_draw_palace_backdrop(const rect_type* rect) {
	if (!palace_backdrop) return false;
	SDL_Rect wanted={rect->left*2,rect->top*2,(rect->right-rect->left)*2,(rect->bottom-rect->top)*2};
	SDL_Rect bounds={0,0,640,384},src;
	if (SDL_IntersectRect(&wanted,&bounds,&src)) {
		SDL_Rect dest=src;
		SDL_BlitSurface(palace_backdrop,&src,current_target_surface,&dest);
	}
	return true;
}

bool sands_draw_palace_flame(SDL_Surface* image,int rid,int x,int y) {
	if (!palace_backdrop || !image || !palace_flame_opacity || rid<151 || rid>159) return false;
	SDL_Surface* source=palace_flames[rid-151]?palace_flames[rid-151]:image;
	SDL_Surface* flame=SDL_ConvertSurfaceFormat(source,SDL_PIXELFORMAT_ARGB8888,0);
	if (!flame) return false;
	if (SDL_LockSurface(flame)!=0) { SDL_FreeSurface(flame); return false; }
	const byte* opacity=palace_flame_opacity+(rid-151)*31*36;
	for (int yy=0;yy<flame->h;++yy) {
		Uint32* p=(Uint32*)((byte*)flame->pixels+yy*flame->pitch);
		int shift = sands_bend_flame(p, flame->w, x, y, yy);
		for (int xx=0;xx<flame->w;++xx) {
			int sx=x+xx,sy=y+yy;
			if (sx<0 || sx>=640 || sy<0 || sy>=384) continue;
			Uint32 bg=*(Uint32*)((byte*)palace_backdrop->pixels+sy*palace_backdrop->pitch+sx*4);
			int a = xx-shift < 0 || xx-shift >= 31 ? 0 : opacity[yy*31+xx-shift];
			p[xx]=(p[xx]&0xff000000u)|
			      (MIN(255,((p[xx]>>16)&255)+((bg>>16)&255)*(255-a)/255)<<16)|
			      (MIN(255,((p[xx]>>8)&255)+((bg>>8)&255)*(255-a)/255)<<8)|
			      MIN(255,(p[xx]&255)+(bg&255)*(255-a)/255);
		}
	}
	SDL_UnlockSurface(flame);
	mark_native_resolution_image(flame);
	draw_native_image_physical(flame,x,y);
	SDL_FreeSurface(flame);
	return true;
}

// Physical coordinates relative to Macintosh VPALACE 275. The FORE
// piece (277) starts four columns later and shares the same opening.
// Each pair is the first and last glass pixel in columns 15 through 50.
// Keep the original rounded corners without importing the ornament.
static bool mirror_glass(int x, int y) {
	static const byte span[][2] = {
		{7,102},{5,104},{4,105},{4,105},{3,105},{3,105},
		{2,105},{2,105},{2,104},{1,104},{1,103},{1,103},
		{1,102},{0,102},{0,101},{0,101},{0,100},{0,100},
		{0, 99},{0, 99},{0, 98},{0, 98},{0, 97},{0, 97},
		{0, 96},{0, 96},{0, 95},{0, 95},{0, 94},{0, 94},
		{0, 93},{0, 93},{0, 92},{0, 91},{0, 90},{0, 88}
	};
	int i = x - 15;
	return i >= 0 && i < (int)COUNT(span) && y >= span[i][0] && y <= span[i][1];
}

static int mirror_sill(int x) {
	return MIN(118, 123 - (x+1)/2);
}

// Only the reflected MID sprite is masked. The real Prince may cross
// the frame, and the narrower FORE art cannot cover a jump above it.
void sands_clip_reflection(SDL_Surface* image, int x, int y, int tilepos) {
	if (image->format->BytesPerPixel != 1 || SDL_LockSurface(image)) return;
	int left = (tilepos%10)*64, top = (tilepos/10)*126;
	for (int j=0; j<image->h; ++j) {
		byte* p = (byte*)image->pixels + j*image->pitch;
		for (int i=0; i<image->w; ++i)
			if (!mirror_glass(x+i-left, y+j-top)) p[i] = 0;
	}
	SDL_UnlockSurface(image);
}

static Uint32 palace_mirror_pixel(int x, int y, bool front) {
	if (!mirror_glass(x,y)) {
		// The near post has a four-pixel return. Keep the polished
		// bronze bevel continuous across the posts and sloping sill.
		if (x < 8) return x == 4 ? 0xff412b23u : 0xff523628u;
		int sill = mirror_sill(x) - y;
		int outer = MIN(MIN(x-8,58-x),sill);
		if (outer == 0) return 0xff412b23u;
		if (outer == 1) return 0xff966948u;
		if (outer == 2) return x > 50 || sill == 2 ? 0xffad8258u : 0xffd7b57cu;
		for (int i=1; i<=2; ++i) {
			if (mirror_glass(x-i,y) || mirror_glass(x+i,y) ||
			    mirror_glass(x,y-i) || mirror_glass(x,y+i))
				return i == 1 ? 0xff523628u : 0xffb28b59u;
		}
		return 0xff815637u;
	}
	if (front) return 0;
	// The glass meets the ceiling. Shade only edges touching bronze.
	int edge = 6;
	for (int i=1; i<=7; ++i) {
		if (!mirror_glass(x-i,y) || !mirror_glass(x+i,y) ||
		    !mirror_glass(x,y+i) || (y>=i && !mirror_glass(x,y-i))) break;
		++edge;
	}
	int u = x-4;
	// Smoky silver backing. A warm bounce near the floor and muted
	// window streaks leave enough contrast for the moving reflection.
	int d=2*y+3*u;
	int shine=MAX(0,32-abs(d-138)) + MAX(0,13-abs(d-184));
	int shade=MAX(0,13-edge)*4;
	int light=106+(100-y)/3+shine-shade;
	int warm=MAX(0,y-61)/3;
	int grain=(u*13+y*7+u*y)%5-2;
	light+=grain;
	int red=light-6+warm, green=light+4+warm/3, blue=light+9-warm/2;
	return 0xff000000u | (red<<16) | (green<<8) | blue;
}

bool sands_draw_palace_floor(SDL_Surface* image,int rid,int x,int y,int blit) {
	if (!palace_backdrop || !palace_light || !image || rid<201 || rid>=371 ||
	    blit==blitters_9_black || blit==blitters_3_xor) return false;
	int slot=rid-201;
	if (!palace_rear_loaded[slot]) {
		int size=0;
		palace_rear_loaded[slot]=1;
		palace_rear_masks[slot]=load_data_from_pak("VPALACE",rid,"bkm",&size);
		if (size!=image->w*image->h) { free(palace_rear_masks[slot]); palace_rear_masks[slot]=NULL; }
	}
	byte* rear=palace_rear_masks[slot];
	if (!palace_floor_loaded[slot]) {
		int size=0;
		palace_floor_loaded[slot]=1;
		palace_floor_masks[slot]=load_data_from_pak("VPALACE",rid,"shn",&size);
		if (size!=image->w*image->h) { free(palace_floor_masks[slot]); palace_floor_masks[slot]=NULL; }
	}
	byte* mask=palace_floor_masks[slot];
	const byte* posts=NULL;
	if (palace_gate_stone && rid>=246 && rid<=268) {
		int gate=rid-246;
		if (!palace_gate_posts_loaded[gate]) {
			int size=0;
			palace_gate_posts_loaded[gate]=1;
			palace_gate_posts[gate]=load_data_from_pak("VPALACE",rid,"gpm",&size);
			if (size!=image->w*image->h) {
				free(palace_gate_posts[gate]); palace_gate_posts[gate]=NULL;
			}
		}
		posts=palace_gate_posts[gate];
	}
	bool mirror = (rid == 275 && image->w == 64 && image->h == 120) ||
	              (rid == 277 && image->w == 40 && image->h == 119);
	if (!mirror && !mask && !rear && !posts) return false;
	if (SDL_ISPIXELFORMAT_INDEXED(image->format->format)) SDL_SetColorKey(image,SDL_TRUE,0);
	SDL_Surface* lit=SDL_ConvertSurfaceFormat(image,SDL_PIXELFORMAT_ARGB8888,0);
	if (!lit) return false;
	if (SDL_LockSurface(lit)!=0) { SDL_FreeSurface(lit); return false; }
	for (int yy=0;yy<lit->h;++yy) {
		Uint32* p=(Uint32*)((byte*)lit->pixels+yy*lit->pitch);
		for (int xx=0;xx<lit->w;++xx) {
			int sx=x+xx,sy=y+yy;
			if (sx<0 || sx>=640 || sy<0 || sy>=384) continue;
			if (mirror) {
				int u = xx + (rid == 277 ? 4 : 0);
				if (u >= 4 && u <= 58 && yy <= mirror_sill(u)) {
					p[xx] = palace_mirror_pixel(u, yy, rid == 277);
					continue;
				}
				// Preserve the BACK paving below the sill and its lighting.
				if (yy < 94 || rid == 277) {
					p[xx] = 0;
					continue;
				}
			}
			int post=posts?posts[yy*lit->w+xx]:0;
			if (post>0 && post<=palace_gate_stone->w && (p[xx]>>24)) {
				/* Baked post strips in moving gate slices retain stationary
				 * physical room UVs; only the bronze bars move. */
				int v=sy%palace_gate_stone->h;
				Uint32 c=*((Uint32*)((byte*)palace_gate_stone->pixels+v*palace_gate_stone->pitch)+post-1);
				p[xx]=(p[xx]&0xff000000u)|(c&0xffffffu);
				continue;
			}
			if (rear && rear[yy*lit->w+xx]) {
				Uint32 bg=*(Uint32*)((byte*)palace_backdrop->pixels+sy*palace_backdrop->pitch+sx*4);
				p[xx]=(p[xx]&0xff000000u)|(bg&0xffffffu);
				continue;
			}
			if (!mask || !mask[yy*lit->w+xx]) continue;
			/* A small warm reflection follows the actual torch above the slab.
			 * Mask excludes joints' undersides, metal, upright columns and actors. */
			int ly=MAX(0,sy-50);
			Uint32 l=palace_light[ly*640+sx];
			p[xx]=(p[xx]&0xff000000u)|(MIN(255,((p[xx]>>16)&255)+(l>>16)/2)<<16)|
			      (MIN(255,((p[xx]>>8)&255)+((l>>8)&255)/2)<<8)|MIN(255,(p[xx]&255)+(l&255)/2);
		}
	}
	SDL_UnlockSurface(lit);
	mark_native_resolution_image(lit);
	draw_native_image_physical_blit(lit,x,y,blit);
	SDL_FreeSurface(lit);
	return true;
}
