// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef PPR_GAMEPAD_H
#define PPR_GAMEPAD_H
#include <SDL.h>

// SDL2 uses the same positional button indices for the different families.
enum pad_family { PAD_XBOX, PAD_PS, PAD_SWITCH };
enum pad_input { SOUTH, EAST, WEST, NORTH, LB, RB, LT, RT, LS, RS, PAD_INPUTS };
enum pad_action { PAD_NONE, PAD_DOWN, PAD_UP, PAD_ACTION, PAD_LEFT, PAD_RIGHT,
                  PAD_PAUSE, PAD_SAVE, PAD_LOAD, PAD_GRAPHICS, PAD_FILTER, PAD_REWIND, PAD_RETRY, PAD_ACTIONS };
static inline enum pad_family pad_family_of(SDL_GameController *pad) {
#if SDL_VERSION_ATLEAST(2,0,12)
	if (pad) switch (SDL_GameControllerGetType(pad)) {
		case SDL_CONTROLLER_TYPE_PS3:
		case SDL_CONTROLLER_TYPE_PS4:
#if SDL_VERSION_ATLEAST(2,0,14)
		case SDL_CONTROLLER_TYPE_PS5:
#endif
			return PAD_PS;
#if SDL_VERSION_ATLEAST(2,24,0)
		case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_LEFT:
		case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT:
		case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_PAIR:
#endif
		case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_PRO: return PAD_SWITCH;
		default: break;
	}
#endif
	return PAD_XBOX;
}

static inline const char *pad_label(SDL_GameController *pad,int index) {
	static const char *const labels[][PAD_INPUTS] = {
		{"A","B","X","Y","LB","RB","LT","RT","L3","R3"},
		{"Cross","Circle","Square","Triangle","L1","R1","L2","R2","L3","R3"},
		{"B","A","Y","X","L","R","ZL","ZR","L3","R3"}
	};
	return labels[pad_family_of(pad)][index];
}

// Startup enumeration and SDL_DEVICEADDED can report the same controller.
static inline SDL_GameController *pad_open(int index) {
	if (!SDL_IsGameController(index)) return NULL;
	SDL_GameController *p=SDL_GameControllerFromInstanceID(SDL_JoystickGetDeviceInstanceID(index));
	return p ? p : SDL_GameControllerOpen(index);
}

extern Uint8 pad_map[PAD_INPUTS];
extern int pad_state[PAD_INPUTS];
extern int pad_lost;
void reset_pad_map(void);
int pad_pressed(int action,int mask);
#endif
