// SPDX-License-Identifier: GPL-3.0-or-later
Exploration explored;
static const byte map_tag[4]={'M','A','P',1};

bool map_available(void) {
	return current_level>=1 && current_level<=14 && start_level>=0 &&
		!demo_mode && !replaying && !recording && !is_cutscene && !is_ending_sequence &&
		Kid.room>=1 && Kid.room<=ROOMCOUNT;
}

void map_reset(void) {
	memset(&explored,0,sizeof(explored));
	memcpy(explored.tag,map_tag,sizeof(map_tag));
}

// Camera changes, retry spawns and rewinds never invent passages.
void map_visit(int from) {
	if (!map_available()) return;
	int room=Kid.room;
	explored.rooms[room-1]|=MAP_VISITED;
	if (from<1 || from>ROOMCOUNT || from==room || !(explored.rooms[from-1]&MAP_VISITED)) return;
	for (int d=0;d<4;d++) {
		if (map_neighbor(from,d)==room) {
			explored.rooms[from-1]|=1<<d;
			break;
		}
	}
}

static void map_restore(const void *data) {
	map_reset();
	if (data && !memcmp(data,map_tag,sizeof(map_tag))) memcpy(&explored,data,sizeof(explored));
	map_visit(0);
}
