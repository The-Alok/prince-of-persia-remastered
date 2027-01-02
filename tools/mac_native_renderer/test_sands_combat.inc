/* Optional replacement-art oracle: explicit physical hand/hilt landmarks.
 * Unlike the original Mac oracle, these correspond to the authored poses. */
typedef struct sands_grip_case {
	short family,frame,body,sword,hx,hy,gx,gy,fallback;
} sands_grip_case;
static int sands_grip_checks;

static void sands_grip_check(int ok,const char* label) {
	++sands_grip_checks;
	if(!ok) { fprintf(stderr,"SANDS GRIP FAIL: %s; frame%d facing%d x%d\n",label,Char.frame,Char.direction,Char.x); assert(ok); }
}

static void sands_grip_point(midtable_type* m,int x,int y,int* px,int* py) {
	image_type* im=get_image(m->chtab_id,m->id); short ox,oy;
	assert(im && get_native_image_origin(im,&ox,&oy));
	int anchor=m->xh*8+m->xl,flip=(m->blit&0x80)!=0;
	/* Body anchors use X280. Weapon anchors already use X320. All
	 * landmarks/origins/deltas below are physical 640x400 pixels. */
	if(m->chtab_id!=id_chtab_0_sword) anchor=calc_screen_x_coord(anchor);
	*px=2*anchor-(flip?im->w-1-ox:ox)+m->render_dx+(flip?im->w-1-x:x);
	*py=2*(m->y+logical_image_height(im)-1)-oy+m->render_dy+y;
}

static SDL_Surface* sands_stow_expected(sands_grip_case* c,midtable_type* body) {
	char path[160];snprintf(path,sizeof(path),".build/sands-time/stow-art/%d.png",c->body);
	SDL_Surface* image=IMG_Load(path);assert(image);
	// Independent reference colors for the six accessory composites. All
	// other pixels, including the moving hand, still compare byte for byte.
	SDL_Surface *rgba=SDL_ConvertSurfaceFormat(image,SDL_PIXELFORMAT_ARGB8888,0); assert(rgba);
	SDL_FreeSurface(image); image=rgba;
	for (int y=0;y<image->h;y++) for(int x=0;x<image->w;x++) {
		Uint32 *p=(Uint32*)((byte*)image->pixels+y*image->pitch)+x;
		if (!(*p>>24)) continue;
		// 572 has a single black eye pixel outside the accessory.
		if (c->body==572 && x==20 && y==10) continue;
		switch (*p & 0xffffff) {
			case 0xdce0e5: *p=0xfff5fcff; break;
			case 0x64676d: *p=0xff8baec6; break;
			case 0x9b9986: *p=0xffc3d7e6; break;
			case 0x4e422e: *p=0xff8299a8; break;
			case 0x2d271b: *p=0xff59748b; break;
			case 0x050505: *p=0xff6889a3; break;
			case 0x0d0a06: *p=0xff967039; break;
			case 0x887040: *p=0xffe4af52; break;
			case 0x231609: *p=0xff996227; break;
			case 0x000004: *p=0xff65462b; break;
			case 0x010101: *p=0xff735230; break;
			case 0: *p=0xff52687a; break;
		}
	}
	FILE* f=fopen(".build/sands-time/stow-art/origins.bin","rb");assert(f);short fields[3],ox=0,oy=0;int found=0;
	while(fread(fields,sizeof(fields),1,f)==1) if(SDL_SwapLE16(fields[0])==c->body) {
		ox=(short)SDL_SwapLE16(fields[1]);oy=(short)SDL_SwapLE16(fields[2]);found=1;break;
	}
	fclose(f);assert(found);
	if(body->blit&0x80) {
		SDL_Surface* flipped=SDL_ConvertSurfaceFormat(image,SDL_PIXELFORMAT_ARGB8888,0);assert(flipped);
		SDL_SetSurfaceBlendMode(image,SDL_BLENDMODE_NONE);
		for(int x=0;x<image->w;++x) {
			SDL_Rect src={x,0,1,image->h},dst={image->w-1-x,0,1,image->h};assert(SDL_BlitSurface(image,&src,flipped,&dst)==0);
		}
		SDL_FreeSurface(image);image=flipped;SDL_SetSurfaceBlendMode(image,SDL_BLENDMODE_BLEND);ox=image->w-1-ox;
	}
	SDL_Surface* expected=SDL_ConvertSurfaceFormat(offscreen_surface,SDL_PIXELFORMAT_ARGB8888,0);assert(expected);
	SDL_FillRect(expected,NULL,SDL_MapRGB(expected->format,31,43,59));
	image_type* base=get_image(body->chtab_id,body->id);
	SDL_Rect position={2*calc_screen_x_coord(body->xh*8+body->xl)-ox,
	 2*(body->y+logical_image_height(base)-1)-oy-3,0,0}; // Sands centerline is three physical rows above DOS.
	assert(SDL_BlitSurface(image,NULL,expected,&position)==0);SDL_FreeSurface(image);return expected;
}

static void sands_grip_render(sands_grip_case* c,int save) {
	int stow=(c->fallback || (!c->family && c->frame==236)) && Char.sword==sword_0_sheathed;
	free_peels(); memset(table_counts,0,sizeof(table_counts));
	current_target_surface=offscreen_surface; SDL_SetClipRect(offscreen_surface,NULL);
	SDL_FillRect(offscreen_surface,NULL,SDL_MapRGB(offscreen_surface->format,31,43,59));
	char_type before=Char,kid=Kid,guard=Guard; dword seed=random_seed;
	load_frame_to_obj(); obj_tilepos=30;
	add_objtable(Char.charid==charid_0_kid?0:2); add_sword_to_objtable();
	sands_grip_check(objtable_count==(stow?1:2),"one stowing composite or body plus held sword submitted");
	draw_objtable_items_at_tile(30);
	midtable_type *body=NULL,*weapon=NULL;
	for(int i=0;i<midtable_count;++i) {
		if(midtable[i].chtab_id==id_chtab_0_sword) weapon=&midtable[i]; else body=&midtable[i];
	}
	assert(body && (stow?!weapon:weapon!=NULL));
	sands_grip_check((body->chtab_id==id_chtab_2_kid?401:751)+body->id==c->body &&
	                (stow || weapon->id+701==c->sword),"actual body/weapon resources match reviewed pose");
	SDL_Surface* stow_expected=stow?sands_stow_expected(c,body):NULL;
	if(!stow) {
		int hx,hy,gx,gy;sands_grip_point(body,c->hx,c->hy,&hx,&hy);sands_grip_point(weapon,c->gx,c->gy,&gx,&gy);
		sands_grip_check(hx==gx && hy==gy,"held hilt coincides exactly with authored hand");
	}
	__real_draw_tables();
	if(stow_expected) { sands_grip_check(combat_same(stow_expected,offscreen_surface),"authored moving-arm/blade composite matches physical oracle");SDL_FreeSurface(stow_expected); }
	sands_grip_check(!memcmp(&before,&Char,sizeof(Char)) && !memcmp(&kid,&Kid,sizeof(Kid)) &&
	                !memcmp(&guard,&Guard,sizeof(Guard)) && seed==random_seed,"rendering preserves gameplay actors/RNG");
	if(save) {
		char name[120]; snprintf(name,sizeof(name),"grip-%s-%03d-%s",combat_folders[c->family],c->frame,Char.direction==dir_0_right?"right":"left");
		save_audit(offscreen_surface,name);
	}
	/* Real peel capture must include the moved weapon's physical bounds. */
	SDL_Surface* baseline=SDL_ConvertSurfaceFormat(offscreen_surface,SDL_PIXELFORMAT_ARGB8888,0);
	assert(baseline); SDL_FillRect(baseline,NULL,SDL_MapRGB(baseline->format,31,43,59));
	current_target_surface=offscreen_surface; restore_peels();
	sands_grip_check(combat_same(baseline,offscreen_surface),"physical sword peel restores all pixels");
	SDL_FreeSurface(baseline);
}

void check_sands_combat(const char* output) {
	assert(uses_sands_time()); audit_output=output; sands_grip_checks=0;
	FILE* f=fopen(".build/sands-time/attachment-oracle.bin","rb"); assert(f);
	sands_grip_case poses[180]; int count=0;
	while(count<180 && fread(&poses[count],sizeof(*poses),1,f)==1) {
		short* fields=(short*)&poses[count]; for(int j=0;j<9;++j) fields[j]=SDL_SwapLE16(fields[j]); ++count;
	}
	fclose(f); assert(count==143);
	char_type kid=Kid,guard=Guard,character=Char; level_type saved_map=level;
	short saved_level=current_level,saved_next=next_level,saved_sword=have_sword; dword seed=random_seed;
	const int levels[]={1,1,6,13,12,3},positions[]={70,113,114,115,200}; int loaded=-1;
	free_peels(); is_cutscene=is_blind_mode=united_with_shadow=draw_mode=0;
	if(offscreen_surface->h!=384) { free_surface(offscreen_surface); offscreen_surface=make_offscreen_buffer(&rect_top); }
	memset(&level,0,sizeof(level)); drawn_room=1; have_sword=-1;
	for(int i=0;i<count;++i) {
		sands_grip_case* c=&poses[i];
		if(loaded!=c->family) {
			load_lev_spr(levels[c->family]); loaded=c->family;
			/* Consume any pending room underlay before isolated actor tests. */
			memset(table_counts,0,sizeof(table_counts)); __real_draw_tables();
		}
		for(int right=0;right<2;++right) for(unsigned p=0;p<sizeof(positions)/sizeof(*positions);++p) {
			Char=(char_type){0}; Char.charid=c->family==0?charid_0_kid:c->family==5?charid_4_skeleton:charid_2_guard;
			Char.frame=c->frame; Char.x=positions[p]; Char.y=168; Char.room=1; Char.alive=-1;
			Char.direction=right?dir_0_right:dir_FF_left;
			Char.sword=(c->fallback || (!c->family && c->frame==236))?sword_0_sheathed:sword_2_drawn;
			if(!c->family) Kid=Char;
			sands_grip_render(c,p==2);
		}
	}
	/* Play the actual draw, pickup, sheath and fast-sheath scripts. */
	load_lev_spr(1);
	const int guard_sequences[]={seq_58_guard_strike,seq_62_parry,seq_57_back_with_sword};
	for(unsigned s=0;s<sizeof(guard_sequences)/sizeof(*guard_sequences);++s) for(int right=0;right<2;++right) {
		Char=(char_type){0};Char.charid=charid_2_guard;Char.x=114;Char.y=168;Char.alive=-1;Char.room=1;
		Char.direction=right?dir_0_right:dir_FF_left;Char.sword=sword_2_drawn;seqtbl_offset_char(guard_sequences[s]);
		for(int tick=0;tick<12;++tick) {
			play_seq();load_frame();sands_grip_case* match=NULL;
			for(int i=0;i<count;++i) if(poses[i].family==1 && poses[i].body==751+cur_frame.image) { match=&poses[i];break; }
			assert(match);sands_grip_render(match,0);
			if(output) { combat_render();char name[120];snprintf(name,sizeof(name),"guard-sequence-%d-%s-%02d-f%03d",guard_sequences[s],right?"right":"left",tick,Char.frame);save_audit(offscreen_surface,name); }
		}
	}
	const int sequences[]={seq_55_draw_sword,seq_91_get_sword,seq_92_put_sword_away,seq_93_put_sword_away_fast};
	int late_seen=0;
	for(unsigned s=0;s<sizeof(sequences)/sizeof(*sequences);++s) for(int right=0;right<2;++right) {
		Char=(char_type){0}; Char.charid=charid_0_kid; Char.x=114; Char.y=168; Char.alive=-1; Char.room=1;
		Char.direction=right?dir_0_right:dir_FF_left;
		/* Gameplay sets the sword state before starting these scripts. */
		Char.sword=sequences[s]==seq_55_draw_sword?sword_2_drawn:sword_0_sheathed; have_sword=-1;
		seqtbl_offset_char(sequences[s]);
		for(int tick=0;tick<24;++tick) {
			play_seq(); Kid=Char; load_frame(); sands_grip_case* match=NULL;
			for(int i=0;i<count;++i) if(!poses[i].family && poses[i].body==401+cur_frame.image) { match=&poses[i]; break; }
			if(match && (match->fallback || ((cur_frame.sword&63) &&
			   (Char.sword!=sword_0_sheathed || (Char.frame>=229 && Char.frame<238))))) {
				sands_grip_render(match,0);
				if(match->fallback) { ++late_seen; sands_grip_check(!sands_time_show_sheathed_sword(),"late sheathing has one held blade, no duplicate waist blade"); }
			} else {
				free_peels(); memset(table_counts,0,sizeof(table_counts)); load_frame_to_obj();obj_tilepos=30;add_objtable(0);add_sword_to_objtable();
				sands_grip_check(objtable_count==1,"completed handoff submits no separate held blade");
				if(Char.frame==134) sands_grip_check(sands_time_show_sheathed_sword(),"completed handoff displays actual waist composite");
			}
			if(output) {
				/* Render final carried poses too, for a complete motion preview. */
				combat_render(); char name[120]; snprintf(name,sizeof(name),"sequence-%d-%s-%02d-f%03d",sequences[s],right?"right":"left",tick,Char.frame);save_audit(offscreen_surface,name);
			}
		}
	}
	sands_grip_check(late_seen>=10,"actual scripts visit late sheathing hand poses");
	for(int frame=236;frame<=240;++frame) {
		Char.frame=Kid.frame=frame; Char.sword=Kid.sword=sword_0_sheathed; have_sword=0;
		memset(table_counts,0,sizeof(table_counts)); load_frame_to_obj();add_objtable(0);add_sword_to_objtable();
		/*236 is still an original pickup pose, whose separate-weapon gate
		 * predates ownership. Do not alter that legacy/gameplay path. */
		sands_grip_check(objtable_count==(frame==236?2:1) && !sands_time_show_sheathed_sword(),"unowned composites suppressed; original pickup weapon gate preserved");
		sands_grip_check(!sands_time_has_stow_pose(frame),"unowned sword cannot enable stowing composite");
	}
	free_peels(); memset(table_counts,0,sizeof(table_counts)); level=saved_map;
	load_lev_spr(saved_level); current_level=saved_level;next_level=saved_next;
	Kid=kid;Guard=guard;Char=character;have_sword=saved_sword;random_seed=seed;
	printf("SANDS GRIP AUDIT: %d checks; 137 hand contacts plus six authored stow composites, six families, both facings, five X phases, physical peels and actual draw/pickup/sheath scripts\n",sands_grip_checks);
}
