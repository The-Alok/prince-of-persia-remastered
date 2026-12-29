// SPDX-License-Identifier: GPL-3.0-or-later
// The main thread publishes room changes under SDL's audio lock.
// The callback never reads game state or takes a gameplay sound slot.
enum { AMB_DUNGEON, AMB_PALACE, AMB_TORCH, AMB_DROP, AMB_COUNT };
typedef struct {
	Uint8 *pcm;
	Uint32 frames, position;
	int gain[2], target[2];
} ambience_track;
static ambience_track ambience[AMB_COUNT];
static bool ambience_loaded, ambience_active;
static int ambience_room;

static void free_ambience(void) {
	// Called after SDL shuts down its audio thread.
	for (int i=0;i<AMB_COUNT;i++) SDL_FreeWAV(ambience[i].pcm);
	memset(ambience,0,sizeof(ambience));
	ambience_loaded=ambience_active=false;
}

static void load_ambience(void) {
	static const char *paths[]={
		"data/ambience/dungeon.wav", "data/ambience/palace.wav",
		"data/ambience/torch.wav", "data/ambience/drop.wav"
	};
	for (int i=0;i<AMB_COUNT;i++) {
		SDL_AudioSpec spec;
		Uint8 *pcm;
		Uint32 bytes;
		if (!SDL_LoadWAV(locate_file(paths[i]),&spec,&pcm,&bytes)) continue;
		if (spec.format!=AUDIO_S16SYS || spec.channels!=1 || spec.freq!=44100 || bytes<2) {
			SDL_FreeWAV(pcm);
			continue;
		}
		ambience[i].pcm=pcm;
		ambience[i].frames=bytes/2;
	}
	ambience_loaded=true;
}

void silence_ambience(void) {
	if (!ambience_loaded) return;
	SDL_LockAudio();
	ambience_active=false;
	SDL_UnlockAudio();
}

void update_ambience(void) {
	if (!ambience_volume || !is_sound_on || demo_mode || is_paused || is_cutscene ||
#ifdef USE_REPLAY
	    (replaying && skipping_replay) ||
#endif
	    is_ending_sequence || current_level<1 || current_level>14 ||
	    drawn_room<1 || drawn_room>ROOMCOUNT || next_level!=current_level) {
		silence_ambience();
		return;
	}
	init_digi();
	if (!digi_audiospec || digi_audiospec->format!=AUDIO_S16SYS) return;
	if (!ambience_loaded) load_ambience();

	int fire[2]={0,0};
	// A torch is drawn one column to the right of its map cell.
	for (int row=0;row<3;row++) for (int col=0;col<10;col++) {
		int room=col ? drawn_room : level.roomlinks[drawn_room-1].left;
		if (room<1 || room>ROOMCOUNT) continue;
		int index=(room-1)*30+row*10+(col ? col-1 : 9);
		byte tile=level.fg[index]&31;
		if ((tile!=tiles_19_torch && tile!=tiles_30_torch_with_debris) || level.bg[index]>=9) continue;
		fire[0]+=14-col;
		fire[1]+=5+col;
	}
	bool palace=custom->tbl_level_type[current_level]!=0;
	int impact=-1;
#ifdef USE_LIGHTING
	if (!palace) impact=room_drip_impact();
#endif
	int volume=MIN(3,ambience_volume);
	int room=current_level*ROOMCOUNT+drawn_room;
	SDL_LockAudio();
	ambience_track *drop=&ambience[AMB_DROP];
	if (ambience_room!=room) drop->position=drop->frames;
	ambience_room=room;
	for (int c=0;c<2;c++) {
		ambience[AMB_DUNGEON].target[c]=palace ? 0 : volume*3600;
		ambience[AMB_PALACE].target[c]=palace ? volume*3600 : 0;
		ambience[AMB_TORCH].target[c]=volume*MIN(24,fire[c])*170;
		if (impact>=0) {
			drop->position=0;
			drop->gain[c]=volume*(2600+(c ? impact : 640-impact)*4);
		}
	}
	ambience_active=true;
	SDL_UnlockAudio();
	if (SDL_GetAudioStatus()==SDL_AUDIO_PAUSED) SDL_PauseAudio(0);
}

static void mix_ambience(Uint8 *stream,int len) {
	if (!ambience_active) return;
	Sint16 *out=(Sint16*)stream;
	for (int i=0;i<len/4;i++,out+=2) {
		int sum[2]={0,0};
		for (int j=0;j<AMB_COUNT;j++) {
			ambience_track *track=&ambience[j];
			if (track->position>=track->frames) continue;
			int sample=((Sint16*)track->pcm)[track->position++];
			if (j!=AMB_DROP && track->position==track->frames) track->position=0;
			for (int c=0;c<2;c++) {
				if (j!=AMB_DROP) {
					int delta=track->target[c]-track->gain[c];
					track->gain[c]+= (delta+(delta>0 ? 4095 : -4095))/4096;
				}
				sum[c]+=sample*track->gain[c]/32768;
			}
		}
		for (int c=0;c<2;c++)
			out[c]=(Sint16)MAX(-32768,MIN(32767,out[c]+sum[c]));
	}
}
