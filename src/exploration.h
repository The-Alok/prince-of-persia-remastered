// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef PPR_EXPLORATION_H
#define PPR_EXPLORATION_H
// The four low bits record departures in link_type order.
enum { MAP_VISITED = 16 };
typedef struct {
	byte tag[4];
	byte rooms[ROOMCOUNT];
} Exploration;

extern Exploration explored;
bool map_available(void);
void map_reset(void);
void map_visit(int from);
static inline int map_neighbor(int room,int dir) {
	const link_type *links=&level.roomlinks[room-1];
	switch (dir) {
		case 0: return links->left;
		case 1: return links->right;
		case 2: return links->up;
		default: return links->down;
	}
}
#endif
