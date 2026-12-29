// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef PPR_SAVE_SLOTS_H
#define PPR_SAVE_SLOTS_H
#include <stdint.h>
#include <stddef.h>
#include <errno.h>
#include <string.h>
#include "presets.h"

#define SLOT_COUNT 6
#define AUTO_SLOT (SLOT_COUNT + 1)
#define SLOT_NAME "PPR-SLOT-%d.SAV"
#define SLOT_W 128
#define SLOT_H 80
// Versioned local format. Bump when the quick_process layout changes.
typedef struct {
	uint32_t version, sequence, level_no, health, capacity, seconds, length;
	uint8_t preview[SLOT_W * SLOT_H * 3];
	uint8_t state[8191];
	uint8_t mode; // Previously zero-filled padding at end of state buffer.
	uint32_t checksum;
} SaveSlot;

// Slot v3 reserves the last 16 bytes of the checksummed state buffer.
// Keep the serialized gameplay fields, exploration data and file size intact.
typedef struct {
	uint64_t saved_at; // Unix seconds, displayed in the player's local time
	uint64_t played_ticks;
} SlotTiming;

#define SLOT_TIMING_OFFSET (sizeof(((SaveSlot*)0)->state) - sizeof(SlotTiming))

static inline SlotTiming slot_timing(const SaveSlot *s) {
	SlotTiming t={0};
	if (s->version==3) memcpy(&t,s->state+SLOT_TIMING_OFFSET,sizeof(t));
	return t;
}

static inline uint32_t slot_checksum(const SaveSlot* s) {
	const unsigned char* p = (const unsigned char*)s;
	uint32_t h = 2166136261u;
	for (size_t k = 0; k < offsetof(SaveSlot, checksum); ++k)
		h = (h ^ p[k]) * 16777619u;
	return h;
}

// Distinguish empty from damaged/incompatible so overwrites always ask.
static inline int slot_read(const char* path, SaveSlot* s) {
	FILE* f = fopen(path, "rb");
	if (!f) return errno == ENOENT ? 0 : -1;
	int ok = fread(s, sizeof(*s), 1, f) == 1 && fgetc(f) == EOF && !ferror(f);
	fclose(f);
	if (!ok || !s->sequence || !s->length || s->length>sizeof(s->state)) return -1;
	if (s->version==1) {
		if (s->mode) return -1;
	} else if (s->version==2 || s->version==3) {
		if (s->mode>=MODE_COUNT || (s->version==3 && s->length>SLOT_TIMING_OFFSET)) return -1;
	} else return -1;
	return s->checksum==slot_checksum(s) ? 1 : -1;
}

int manual_slot_read(int index, SaveSlot* s);
extern int pending_slot; // positive saves, negative loads, 1-based
#endif
