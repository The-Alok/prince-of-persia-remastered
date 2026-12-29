// SPDX-License-Identifier: GPL-3.0-or-later
#include "common.h"
#include <assert.h>

// Drive SDL's normal mixer manually at 12 game ticks per second.
void __wrap_SDL_PauseAudio(int pause) { (void)pause; }
void audio_callback(void *,Uint8 *,int);
static Sint16 pcm[3675*2];
static long long render(int channel) {
	audio_callback(NULL,(Uint8*)pcm,sizeof(pcm));
	long long energy=0;
	for (int i=channel;i<COUNT(pcm);i+=2) energy+=abs(pcm[i]);
	return energy;
}

void __wrap_check_quick_op(void) {
	stop_sounds();
	assert(!check_sound_playing() && ambience_volume==2);
	ambience_volume=0;
	dword seed=random_seed;
	turn_sound_on_off(15);
	enable_music=0;
	update_ambience();
	assert(!render(0));
	ambience_volume=2;
	FILE *out=fopen(getenv("AMB_OUTPUT"),"wb");
	assert(out);
	int impacts=0;
	for (int i=0;i<120;i++) {
		if (i==72) {
			// Transition to a palace with no torches.
			current_level=next_level=4;
			memset(level.fg,0,sizeof(level.fg));
		}
		if (i<72 && room_drip_impact()>=0) impacts++;
		update_ambience();
		assert(!check_sound_playing());
		assert(render(0)>0);
		assert(fwrite(pcm,sizeof(pcm),1,out)==1);
		advance_room_particles();
	}
	fclose(out);
	assert(impacts==1 && random_seed==seed);
	is_paused=1; update_ambience(); assert(!render(0)); is_paused=0;
	is_cutscene=1; update_ambience(); assert(!render(0)); is_cutscene=0;
	update_ambience(); assert(render(0));
	turn_sound_on_off(0); assert(!render(0));
	turn_sound_on_off(15);
	ambience_volume=0; update_ambience(); assert(!render(0));
	// Isolate directional sound by comparing both channels in the same buffer.
	ambience_volume=3;
	drawn_room=1;
	memset(level.fg,0,sizeof(level.fg));
	memset(level.bg,0,sizeof(level.bg));
	level.roomlinks[0].left=2;
	for (int col=-1;col<=9;col++) {
		if (col!=-1 && col!=8 && col!=9) continue;
		memset(level.fg,0,sizeof(level.fg));
		level.fg[col<0?39:col]=tiles_19_torch;
		update_ambience();
		for (int i=0;i<10;i++) render(0);
		long long left=0,right=0;
		for (int i=0;i<COUNT(pcm);i+=2) {
			left+=abs(pcm[i]); right+=abs(pcm[i+1]);
		}
		if (col<0) assert(left>right);
		if (col==8) assert(right>left);
		if (col==9) assert(left==right);
	}
	// A short digital effect must still end normally while the room loops.
	short impulse[2]={30000,-30000};
	sound_buffer_type effect={.type=sound_digi_converted};
	effect.converted.samples=impulse;
	effect.converted.length=sizeof(impulse);
	play_sound_from_buffer(&effect);
	assert(check_sound_playing());
	render(0);
	assert(pcm[0]>25000 && pcm[1]<-25000);
	assert(render(0)>0 && !check_sound_playing());
	puts("PASS: ambience, directional fire, drop timing, pause, mute, cutscenes, RNG and level completion");
	exit(0);
}
