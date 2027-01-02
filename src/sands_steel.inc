// SPDX-License-Identifier: GPL-3.0-or-later
// Refinish the 34 weapon poses and both pickup sprites once on unpacking.
// Read the unmodified indices from the PAK, including opaque black contour
// pixels. Keep SHPD origins and pickup glint rays.
static void sands_finish_weapon(SDL_Surface *image, const byte *src, int rid) {
	static const SDL_Color metal[] = {
		{76,99,118,255}, {94,122,144,255}, {115,144,168,255}, {143,170,190,255},
		{164,194,211,255}, {188,213,228,255}, {209,231,243,255}, {228,245,253,255},
		{246,253,255,255}, {255,255,255,255}, {96,57,24,255}, {202,149,66,255}
	};
	const int first = 256 - (int)(sizeof(metal)/sizeof(metal[0]));
	SDL_SetPaletteColors(image->format->palette,metal,first,256-first);
	const int w=image->w, h=image->h;
	// The guard stance has black motion hatching below the blade.
	// Exclude it before finding the bevel or it turns into bright steel.
	byte stance[17][43];
	if (rid == 704 && w == 43 && h == 17 && SDL_crc32(0, src, sizeof(stance)) == 0x4c51b1feu) {
		static const byte start[] = {0,0,0,0,0,3,5,7,9,13,25,28,28,28,28,28,28};
		memcpy(stance, src, sizeof(stance));
		for (int y=5; y<h; ++y) memset(stance[y], 0, start[y]);
		src = (const byte*)stance;
	}
	SDL_Color *palette=image->format->palette->colors;
	for (int y=0;y<h;y++) for (int x=0;x<w;x++) {
		int i=y*w+x;
		byte *p=(byte*)image->pixels+y*image->pitch+x;
		if (!src[i]) { *p=0; continue; }
		SDL_Color c=palette[src[i]];
		bool high=!y || !src[i-w], low=y==h-1 || !src[i+w];
		bool left=!x || !src[i-1], right=x==w-1 || !src[i+1];
		// Keep bronze fittings distinct even where they share the same
		// black outline as the blade. Leave the grip's wood grain intact.
		if (c.r>c.b+20) continue;
		if (c.r<50 && c.b<50) {
			bool grip=false;
			for (int dy=-1;dy<=1;dy++) for (int dx=-1;dx<=1;dx++) {
				if (x+dx<0 || x+dx>=w || y+dy<0 || y+dy>=h) continue;
				SDL_Color near_color=palette[src[i+dy*w+dx]];
				if (near_color.r>near_color.b+20) grip=true;
			}
			if (grip) { *p=first+10+(high || left); continue; }
		}
		// A bright bevel, darker underside and an oblique band of reflected
		// light. Its position changes with the angle of the blade.
		int phase=(x*3+y*2+2*h)%47;
		int gleam=abs(phase-23);
		int shade=(high || (left && h>w)) ? 7 : (low || right || left) ? 0 :
		          c.b>224 ? 6 : c.b>165 ? 4 : 2;
		shade+=gleam<3 ? 4 : gleam<9 ? 2 : gleam<15 ? 1 : 0;
		if (c.r>=240 && c.g>=235) shade=9;
		*p=first+(shade>9 ? 9 : shade);
	}
}

// The carried and stowing blades were composited with a dedicated, reduced
// accessory palette. Its indices vary by pose. Match exact RGB swatches,
// limiting shared blacks to the immediate neighborhood of the accessory.
static void sands_finish_carried(SDL_Surface *image,const byte *src,int count) {
	static const Uint32 paint[][2]={
		{0xdce0e5,0xf5fcff}, {0x64676d,0x8baec6}, {0x9b9986,0xc3d7e6},
		{0x4e422e,0x8299a8}, {0x2d271b,0x59748b}, {0x050505,0x6889a3},
		{0x0d0a06,0x967039}, {0x887040,0xe4af52}, {0x231609,0x996227},
		{0x000004,0x65462b}, {0x000000,0x52687a}, {0x010101,0x735230}
	};
	enum { n=SDL_arraysize(paint), first=256-n };
	if (count>first) return;
	byte replacement[256]={0};
	SDL_Color colors[n];
	for (int j=0;j<n;j++) {
		Uint32 rgb=paint[j][1];
		colors[j]=(SDL_Color){rgb>>16,rgb>>8,rgb,255};
		for (int i=1;i<count;i++) {
			SDL_Color c=image->format->palette->colors[i];
			if (((Uint32)c.r<<16 | c.g<<8 | c.b)==paint[j][0]) replacement[i]=first+j;
		}
	}
	SDL_SetPaletteColors(image->format->palette,colors,first,n);
	int w=image->w,h=image->h;
	for (int y=0;y<h;y++) for (int x=0;x<w;x++) {
		byte color=replacement[src[y*w+x]];
		if (!color) continue;
		if (color>=254) {
			bool accessory=false;
			for (int yy=y-1;yy<=y+1;yy++) for (int xx=x-1;xx<=x+1;xx++) {
				if (yy<0 || yy>=h || xx<0 || xx>=w) continue;
				byte neighbor=replacement[src[yy*w+xx]];
				if (neighbor && neighbor<254) accessory=true;
			}
			if (!accessory) continue;
		}
		*((byte*)image->pixels+y*image->pitch+x)=color;
	}
}
