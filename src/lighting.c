/*
SDLPoP, a port/conversion of the DOS game Prince of Persia.
Copyright (C) 2013-2025  Dávid Nagy

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program.  If not, see <https://www.gnu.org/licenses/>.

The authors of this program may be contacted at https://forum.princed.org
*/

#include "common.h"

#ifdef USE_LIGHTING

// The light field is presentation-only. It never touches the gameplay surfaces
// used for dirty rectangles, screenshots of entire levels or replay state.
enum { LIGHT_W=640, LIGHT_H=384, RADIUS=142 };
static byte energy[LIGHT_H][LIGHT_W];
static byte falloff[RADIUS*RADIUS];

static void add_torch(int cx,int cy,int frame) {
	// Follow the nine existing poses without consuming RNG or changing timers.
	static const byte pulse[9]={128,136,139,130,125,132,127,118,121};
	int gain=enable_flash ? pulse[frame] : 128;
	if (!falloff[0]) {
		// A small bright core and a broader pool with zero slope at the edge.
		for (int i=0;i<COUNT(falloff);i++) {
			double r=(double)i/COUNT(falloff);
			falloff[i]=(byte)(0.5+(1-r)*(1-r)*(50/(1+2*r)+40/(1+75*r)));
		}
	}
	for (int y=MAX(0,cy-RADIUS+1);y<MIN(LIGHT_H,cy+RADIUS);y++) {
		int yy=(y-cy)*(y-cy);
		byte *line=energy[upside_down ? LIGHT_H-1-y : y];
		for (int x=MAX(0,cx-RADIUS+1);x<MIN(LIGHT_W,cx+RADIUS);x++) {
			int d=yy+(x-cx)*(x-cx);
			if (d>=COUNT(falloff)) continue;
			int amount=(gain*falloff[d]+64)>>7;
			line[x]=MIN(116,line[x]+amount);
		}
	}
}

// One possible source per visible cell, including the left-room edge.
static SDL_Point flame_centers[30];
static int collect_flames(bool palace,Uint32 ticks) {
	if ((!warm_torchlight && !dust_and_embers) || !chtab_addrs[id_chtab_1_flameswordpotion]) return 0;
	int count=0;
	bool native=uses_mac_native_full();

	// The compositor draws the torch belonging to the tile on the left.
	// Column zero therefore uses the last column of the linked room.
	for (int row=0;row<3;row++) for (int col=0;col<10;col++) {
		int room=col ? drawn_room : level.roomlinks[drawn_room-1].left;
		if (room<1 || room>ROOMCOUNT) continue;
		int index=(room-1)*30+row*10+(col?col-1:9);
		int tile=level.fg[index]&31,frame=level.bg[index];
		if ((tile!=tiles_19_torch && tile!=tiles_30_torch_with_debris) || frame>=9) continue;
		image_type *image=get_image(id_chtab_1_flameswordpotion,frame);
		if (!image) continue;
		// Same logical anchors and physical SHPD origin as the BACK/MID flame.
		int x=(32*col+8)*2,y=(63*row+23)*2;
		int w=logical_image_width(image)*2,h=logical_image_height(image)*2;
		if (native) {
			short ox=0,oy=0;
			w=image->w;h=image->h;
			if (!get_native_image_origin(image,&ox,&oy)) oy=h;
			x+=2*palace-ox;
			y=(63*row+19-2*palace)*2-oy;
		} else y-=h;
		SDL_Point center={x+w/2,y+h*3/5};
		if (warm_torchlight) {
			if (!count) memset(energy,0,sizeof(energy));
			add_torch(center.x,center.y,(frame+ticks)%9);
		}
		flame_centers[count++]=center;
	}
	return count;
}

#include "ambient_lighting.inc"
#include "room_particles.inc"
#include "room_weather.inc"

bool compose_room_lighting(SDL_Surface *source, SDL_Surface *dest) {
	return compose_room_preview(source,dest,0);
}

// A menu may advance the visual effects independently of the simulation.
bool compose_room_preview(SDL_Surface *source, SDL_Surface *dest, Uint32 ticks) {
	if (!source || !dest || source==dest || !offscreen_surface ||
	    offscreen_surface->h!=LIGHT_H || source->w!=LIGHT_W || source->h<LIGHT_H ||
	    dest->w!=source->w || dest->h!=source->h || dest->format->format!=SDL_PIXELFORMAT_RGB24 ||
	    !drawn_room || drawn_room>ROOMCOUNT || current_level<1 || current_level>14 ||
	    start_level<0 || is_cutscene || is_ending_sequence || is_blind_mode || is_global_fading) return false;
	bool palace=custom->tbl_level_type[current_level]!=0;
	int flames=collect_flames(palace,ticks);
	bool lit=warm_torchlight && flames;
	if (!lit && !ambient_lighting && !dust_and_embers && !drips_and_sunbeams) return false;
	if (ambient_lighting) prepare_ambient(palace);
	if (SDL_BlitSurface(source,NULL,dest,NULL)!=0) return false;
	if (SDL_MUSTLOCK(dest) && SDL_LockSurface(dest)!=0) return false;
	if (lit || ambient_lighting) for (int y=0;y<LIGHT_H;y++) {
		byte *p=(byte*)dest->pixels+y*dest->pitch;
		for (int x=0;x<LIGHT_W;x++,p+=3) {
			int a=lit ? energy[y][x] : 0;
			if (ambient_lighting) apply_ambient(p,x,upside_down?LIGHT_H-1-y:y,palace,a);
			if (!a) continue;
			// Screen blend keeps flame highlights and wall texture intact.
			p[0]+=((255-p[0])*a+128)>>8;
			p[1]+=((255-p[1])*a*7+2048)>>12;
			p[2]+=((255-p[2])*a+2048)>>12;
		}
	}
	if (drips_and_sunbeams) {
		if (palace) draw_sunbeams(dest);
		else drip_frame(dest,particle_frame+ticks);
	}
	if (dust_and_embers) draw_room_particles(dest,palace,flames,particle_frame+ticks);
	if (SDL_MUSTLOCK(dest)) SDL_UnlockSurface(dest);
	return true;
}

image_type* screen_overlay = NULL;
Uint32 bgcolor;

const char mask_filename[] = "data/light.png";
const Uint8 ambient_level = 128;

// Called once at startup.
void init_lighting() {
	if (!enable_lighting) return;

	lighting_mask = IMG_Load(locate_file(mask_filename));
	if (lighting_mask == NULL) {
		sdlperror("IMG_Load (lighting_mask)");
		enable_lighting = 0;
		return;
	}

	screen_overlay = SDL_CreateRGBSurface(0, 320 * get_render_scale(), 192 * get_render_scale(), 32, Rmsk, Gmsk, Bmsk, Amsk);
	if (screen_overlay == NULL) {
		sdlperror("SDL_CreateRGBSurface (screen_overlay)");
		enable_lighting = 0;
		return;
	}

	// "color modulate", i.e. multiply.
	int result = SDL_SetSurfaceBlendMode(screen_overlay, SDL_BLENDMODE_MOD);
	if (result != 0) {
		sdlperror("SDL_SetSurfaceBlendMode (screen_overlay)");
	}

	result = SDL_SetSurfaceBlendMode(lighting_mask, SDL_BLENDMODE_ADD);
	if (result != 0) {
		sdlperror("SDL_SetSurfaceBlendMode (lighting_mask)");
	}

	// ambient lighting
	bgcolor = SDL_MapRGBA(screen_overlay->format, ambient_level, ambient_level, ambient_level, SDL_ALPHA_OPAQUE);
}

// Recreate the lighting overlay based on the torches in the current room.
// Called when the current room changes.
void redraw_lighting() {
	if (!enable_lighting) return;
	if (lighting_mask == NULL) return;
	if (curr_room_tiles == NULL) return;
	if (is_cutscene) return;

	int result = SDL_FillRect(screen_overlay, NULL, bgcolor);
	if (result != 0) {
		sdlperror("SDL_FillRect (screen_overlay)");
	}

	// TODO: Also process nearby offscreen torches?
	for (int tile_pos = 0; tile_pos < 30; tile_pos++) {
		int tile_type = curr_room_tiles[tile_pos] & 0x1F;
		if (tile_type == tiles_19_torch || tile_type == tiles_30_torch_with_debris) {
			// Center of the flame.
			int x = (tile_pos%10)*32+48;
			int y = (tile_pos/10)*63+22;

			// Align the center of lighting mask to the center of the flame.
			SDL_Rect dest_rect;
			dest_rect.x = x * get_render_scale() - (lighting_mask->w * get_render_scale()) / 2;
			dest_rect.y = y * get_render_scale() - (lighting_mask->h * get_render_scale()) / 2;
			dest_rect.w = lighting_mask->w * get_render_scale();
			dest_rect.h = lighting_mask->h * get_render_scale();

			int result = SDL_BlitScaled(lighting_mask, NULL, screen_overlay, &dest_rect);
			if (result != 0) {
				sdlperror("SDL_BlitSurface (lighting_mask)");
			}
		}
	}
	if (upside_down) {
		flip_screen(screen_overlay);
	}
}

// Copy a part of the lighting overlay onto the screen.
// Called when the screen is updated.
void update_lighting(const rect_type* target_rect_ptr) {
	if (!enable_lighting) return;
	if (lighting_mask == NULL) return;
	if (curr_room_tiles == NULL) return;
	if (is_cutscene) return;

	SDL_Rect sdlrect;
	rect_to_sdlrect(target_rect_ptr, &sdlrect);
	int result = SDL_BlitSurface(screen_overlay, &sdlrect, onscreen_surface_, &sdlrect);
	if (result != 0) {
		sdlperror("SDL_BlitSurface (screen_overlay)");
	}
}

#endif // USE_LIGHTING
