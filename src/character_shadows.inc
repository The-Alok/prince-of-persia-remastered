// SPDX-License-Identifier: GPL-3.0-or-later
// Draw onto the floor before the MID actors and FORE occluders. Save the
// affected rectangle just like an actor, so partial redraws leave no trail.

static int shadow_tile(int col, int row) {
	int room = drawn_room;
	if (col == -1) {
		room = level.roomlinks[room - 1].left;
		col = 9;
	}
	if (room < 1 || room > ROOMCOUNT || col < 0 || col >= 10) return tiles_20_wall;
	int pos = (room - 1) * 30 + row * 10 + col;
	byte tile = level.fg[pos] & 31, mod = level.bg[pos];
	return resolve_tile_appearance(&tile, &mod);
}

// Read the lowest occupied band of the submitted body. This follows the
// pose through turns, crouches and sword stances without including a
// separate weapon, a reflected actor or the shadow prince's XOR sprites.
static bool shadow_feet(const objtable_type *body, int *center, int *width, int *sole_y) {
	SDL_Surface *image = get_image(body->chtab_id, body->id);
	if (!image || image->format->BytesPerPixel != 1) return false;
	bool native = is_native_resolution_image(image);
	short ox = 0, oy = 0;
	if (native && !get_native_image_origin(image, &ox, &oy)) return false;
	int scale = native ? 1 : 2;
	int left = image->w, right = -1, bottom = -1;
	if (SDL_MUSTLOCK(image) && SDL_LockSurface(image)) return false;
	for (int y = image->h - 1; y >= 0 && (bottom < 0 || (bottom - y) * scale < 9); --y) {
		const byte *line = (const byte *)image->pixels + y * image->pitch;
		for (int x = 0; x < image->w; ++x) if (line[x]) {
			if (bottom < 0) bottom = y;
			left = MIN(left, x);
			right = MAX(right, x);
		}
	}
	if (SDL_MUSTLOCK(image)) SDL_UnlockSurface(image);
	if (bottom < 0) return false;
	// Same X280 -> logical X320 -> physical X640 bridge as draw_mid.
	int anchor = 2 * calc_screen_x_coord(body->xh * 8 + body->xl);
	int offset = (left + right) * scale / 2 - ox;
	if (body->direction == dir_0_right) offset = -offset - (native ? 0 : 2);
	*center = anchor + offset + body->render_dx;
	*width = (right - left + 1) * scale;
	if (native && sole_y) *sole_y = 2 * body->y + body->render_dy - oy + bottom;
	return true;
}

// Project the indexed body and its weapon into a small floor strip, in
// physical pixels relative to the feet. Two torches share one opacity
// mask so their overlap never doubles the darkness under the actor.
enum { CAST_REACH = 60, CAST_WIDTH = 2 * CAST_REACH + 1, CAST_HEIGHT = 7 };
typedef struct {
	SDL_Point flame;
	int skew, opacity;
} shadow_light;

static int shadow_lights(int cx, int cy, int row, const byte *tiles, shadow_light lights[2]) {
	int count = 0;
	for (int col = 0; col < 10; ++col) {
		SDL_Point flame;
		if (room_torch_frame(row, col, &flame) < 0) continue;
		int dx = cx - flame.x, distance = abs(dx);
		if (distance >= 168 || cy <= flame.y) continue;
		bool blocked = false;
		for (int i = MIN(cx, flame.x) / 64; i <= MAX(cx, flame.x) / 64; ++i) {
			if (i >= 0 && i < 10 && tiles[i + 1] == tiles_20_wall) blocked = true;
		}
		if (blocked) continue;
		int skew = dx * 64 / (cy - flame.y);
		int opacity = 38 * (168 - distance) * (168 + distance) / (168 * 168);
		shadow_light light = {flame, MAX(-44, MIN(44, skew)), opacity};
		if (count < 2) lights[count++] = light;
		else {
			int weaker = lights[0].opacity < lights[1].opacity ? 0 : 1;
			if (opacity > lights[weaker].opacity) lights[weaker] = light;
		}
	}
	return count;
}

static void project_shadow(const objtable_type *part, int cx, int cy,
                           const shadow_light *lights, int count, byte cast[][CAST_WIDTH]) {
	SDL_Surface *image = get_image(part->chtab_id, part->id);
	if (!image || image->format->BytesPerPixel != 1) return;
	bool native = is_native_resolution_image(image);
	int scale = native ? 1 : 2;
	short ox = 0, oy = 0;
	if (native && !get_native_image_origin(image, &ox, &oy)) return;
	// Swords have already crossed from X280 into logical X320.
	int anchor = part->xh * 8 + part->xl;
	if (part->chtab_id != id_chtab_0_sword) anchor = calc_screen_x_coord(anchor);
	int left = 2 * anchor + part->render_dx - cx;
	int top = 2 * part->y + part->render_dy - (native ? oy : 2 * (image->h - 1));
	if (SDL_MUSTLOCK(image) && SDL_LockSurface(image)) return;
	for (int y = 0; y < image->h; ++y) {
		int height = cy - top - y * scale;
		if (height < 0) break;
		int depth = MIN(CAST_HEIGHT - 1, (height + 8) / 16);
		const byte *line = (const byte *)image->pixels + y * image->pitch;
		for (int x = 0; x < image->w; ++x) if (line[x]) {
			int offset = x * scale - ox;
			if (part->direction == dir_0_right) offset = -offset - (native ? 0 : 2);
			for (int i = 0; i < count; ++i) {
				int px = CAST_REACH + ((left + offset) * 48 + height * lights[i].skew) / 64;
				if (px < 0 || px >= CAST_WIDTH) continue;
				cast[depth][px] = MAX(cast[depth][px], lights[i].opacity);
			}
		}
	}
	if (SDL_MUSTLOCK(image)) SDL_UnlockSurface(image);
}

// Soft edges on the compressed silhouette, including a taper at the
// 60-pixel limit. A short separable blur avoids per-frame surface allocation.
static void soften_shadow(byte cast[][CAST_WIDTH], byte soft[][CAST_WIDTH]) {
	for (int y = 0; y < CAST_HEIGHT; ++y) {
		int sum = 0;
		for (int x = -3; x < CAST_WIDTH; ++x) {
			if (x + 3 < CAST_WIDTH) sum += cast[y][x + 3];
			if (x >= 4) sum -= cast[y][x - 4];
			if (x >= 0) soft[y][x] = (sum + 3) / 7;
		}
	}
}

static int projected_opacity(const byte soft[][CAST_WIDTH], int x, int y) {
	int sum = 0;
	for (int i = MAX(0, y - 3); i <= MIN(CAST_HEIGHT - 1, y + 3); ++i)
		sum += soft[i][x + CAST_REACH] * (4 - abs(y - i));
	return sum * MIN(6, CAST_REACH - abs(x)) / (6 * 16);
}

static bool shadow_scene(void) {
	return !is_blind_mode && !is_cutscene && !is_ending_sequence && drawn_room >= 1 &&
	       drawn_room <= ROOMCOUNT && current_level >= 1 && current_level <= 14 &&
	       current_target_surface->h == 384 && current_target_surface->format->BytesPerPixel >= 3;
}

static const char_type *shadow_actor(const objtable_type *body) {
	const char_type *actor;
	if (body->obj_type == 0 && Kid.charid == charid_0_kid) actor = &Kid;
	else if (body->obj_type == 2 && (Guard.charid == charid_2_guard || Guard.charid == charid_4_skeleton))
		actor = &Guard;
	else return NULL;
	int row = actor->curr_row;
	if (actor->room != drawn_room || row < 0 || row > 2 || actor->direction == dir_56_none ||
	    actor->alive >= 0 || body->id == 255 || actor->action == actions_2_hang_climb ||
	    actor->action == actions_6_hang_straight ||
	    (actor->frame >= frame_81_hangdrop_1 && actor->frame <= frame_99_hanging_13) ||
	    (actor->frame >= frame_135_climbing_1 && actor->frame <= frame_149_climbing_15) ||
	    (actor->frame >= frame_217_exit_stairs_1 && actor->frame <= frame_228_exit_stairs_12)) return NULL;

	return actor;
}

// Darken the opaque pixels of the final flipped/clipped body just after its
// MID blit. Work in physical pixels so the fade stays fixed to the flame
// through pose changes. Never edit the shared sprite or palette.
static void shade_actor(SDL_Surface *image, int left, int top, int row) {
	if (!dynamic_character_shadows || !shadow_scene() || image->format->BytesPerPixel != 1) return;
	SDL_Surface *dst = current_target_surface;
	int scale = is_native_resolution_image(image) ? 1 : 2;
	SDL_Rect bounds = {left, top, image->w * scale, image->h * scale}, clip, visible;
	SDL_GetClipRect(dst, &clip);
	if (!SDL_IntersectRect(&bounds, &clip, &visible)) return;
	byte tiles[11];
	for (int col = -1; col < 10; ++col) tiles[col + 1] = shadow_tile(col, row);
	shadow_light lights[2];
	int count = shadow_lights(left + bounds.w / 2, y_land[row + 1] * 2 + 1, row, tiles, lights);
	if (!count) return;

	if (SDL_MUSTLOCK(image) && SDL_LockSurface(image)) return;
	if (SDL_MUSTLOCK(dst) && SDL_LockSurface(dst)) {
		if (SDL_MUSTLOCK(image)) SDL_UnlockSurface(image);
		return;
	}
	for (int y = visible.y; y < visible.y + visible.h; ++y) {
		const byte *mask = (const byte *)image->pixels + ((y - top) / scale) * image->pitch;
		byte *line = (byte *)dst->pixels + y * dst->pitch;
		for (int x = visible.x; x < visible.x + visible.w; ++x) {
			if (!mask[(x - left) / scale]) continue;
			// Soft falloff around the flame. Use the strongest contribution
			// only, capped at 1/8 to preserve detail under overlapping lights.
			int shade = 0;
			for (int i = 0; i < count; ++i) {
				int dx = x - lights[i].flame.x, dy = y - lights[i].flame.y;
				int weight = 128 - (2 * dx * dx + dy * dy) / 128;
				if (weight > 0) shade = MAX(shade, (weight * weight + 256) / 512);
			}
			if (!shade) continue;
			byte *pixel = line + x * dst->format->BytesPerPixel;
			for (int c = 0; c < 3; ++c) pixel[c] -= (pixel[c] * shade + 128) >> 8;
		}
	}
	if (SDL_MUSTLOCK(dst)) SDL_UnlockSurface(dst);
	if (SDL_MUSTLOCK(image)) SDL_UnlockSurface(image);
}

static void draw_ground_contact(int index, const char_type *actor) {
	const objtable_type *body = &objtable[index];
	int row = actor->curr_row;
	int floor_y = y_land[row + 1] * 2;
	int rise = floor_y - actor->y * 2;
	int cy = floor_y + 1 + body->render_dy;
	// A grounded fighter plants the forward boot deeper on the floor.
	// Reuse the body scan for its physical Y. Airborne shadows stay on
	// the floor even when a falling guard reuses a combat sprite.
	bool planted = uses_mac_native_full() && rise <= 0 &&
	               actor->frame >= frame_150_parry && actor->frame <= frame_175_jumpfall_5 &&
	               actor->action != actions_3_in_midair && actor->action != actions_4_in_freefall;
	int cx, span;
	if (rise < -4 || rise >= 72 || !shadow_feet(body, &cx, &span, planted ? &cy : NULL)) return;
	rise = MAX(0, rise);
	// A split stride in the air should not widen the contact as the
	// actor rises. Ease toward a compact footprint independent of stance.
	int radius = MIN(42, 17 + span / 2);
	int rx = radius - (radius - 13) * rise / 72;
	int ry = 7 - rise / 24;
	int strength = 46 * (72 - rise) / 72;
	// The top plane recedes two physical columns per pixel of depth.
	// Test each sample against its supporting tile, including linked edges.
	int front = (row + 1) * 126 + (uses_mac_native_full() ? MAC_ACTOR_FLOOR_DY : 0);
	int support = cx - 2 * (front - cy);
	if (support < -64 || support >= 640) return;
	byte tiles[11];
	for (int col = -1; col < 10; ++col) tiles[col + 1] = shadow_tile(col, row);
	int base = (support + 64) / 64;
	if (!tile_is_floor(tiles[base])) return;
	// Stop at the first gap. A cast must not jump to a different platform.
	int first = base, last = base;
	while (first && tile_is_floor(tiles[first - 1])) --first;
	while (last < 10 && tile_is_floor(tiles[last + 1])) ++last;

	shadow_light lights[2];
	// As the feet lift, lose the directional detail first. The softer
	// contact persists to 72 pixels of clearance.
	int count = rise < 40 ? shadow_lights(cx, cy, row, tiles, lights) : 0;
	byte soft[CAST_HEIGHT][CAST_WIDTH];
	if (count) {
		byte cast[CAST_HEIGHT][CAST_WIDTH] = {{0}};
		project_shadow(body, cx, cy, lights, count, cast);
		// draw_kid/draw_guard submit the sword after an optional hurt splash.
		int next = index + 1;
		if (next < objtable_count && next < COUNT(objtable) && objtable[next].obj_type == 5) ++next;
		if (next < objtable_count && next < COUNT(objtable) && objtable[next].obj_type == 3)
			project_shadow(&objtable[next], cx, cy, lights, count, cast);
		soften_shadow(cast, soft);
	}
	SDL_Surface *dst = current_target_surface;
	int reach = count ? CAST_REACH : rx;
	int end = MIN(front, cy + (count ? CAST_HEIGHT + 3 : ry + 1));
	SDL_Rect clip, visible, area = {cx - reach, cy - ry, 2 * reach + 1, end - cy + ry};
	SDL_GetClipRect(dst, &clip);
	if (!SDL_IntersectRect(&area, &clip, &visible)) return;
	rect_type dirty = {visible.y / 2, visible.x / 2,
	                   (visible.y + visible.h + 1) / 2, (visible.x + visible.w + 1) / 2};
	add_peel(dirty.left, dirty.right, dirty.top, dirty.bottom - dirty.top);
	if (need_drects) add_drect(&dirty);
	if (SDL_MUSTLOCK(dst) && SDL_LockSurface(dst)) return;
	for (int y = visible.y; y < visible.y + visible.h && y < front; ++y) {
		byte *line = (byte *)dst->pixels + y * dst->pitch;
		int dy = y - cy;
		int depth = 2 * (front - y);
		for (int x = visible.x; x < visible.x + visible.w; ++x) {
			int tile = (x + 64 - depth) / 64;
			if (tile < first || tile > last || tiles[x / 64 + 1] == tiles_20_wall) continue;
			int dx = x - cx;
			int falloff = MAX(0, 256 - 256 * dx * dx / (rx * rx) - 256 * dy * dy / (ry * ry));
			int shade = strength * falloff * (512 + falloff) / (256 * 768);
			if (count) {
				int projected = projected_opacity(soft, dx, dy) * (40 - rise) / 40;
				shade = MAX(shade, projected);
			}
			if (!shade) continue;
			byte *pixel = line + x * dst->format->BytesPerPixel;
			for (int c = 0; c < 3; ++c) pixel[c] -= (pixel[c] * shade + 128) >> 8;
		}
	}
	if (SDL_MUSTLOCK(dst)) SDL_UnlockSurface(dst);
}

static void draw_character_shadows(void) {
	if (!shadow_scene()) return;
	// Reserve room for every existing MID peel even in crowded mod rooms.
	for (int i = 0; i < objtable_count && i < COUNT(objtable); ++i) {
		if (peels_count + midtable_count >= COUNT(peels_table)) break;
		const char_type *actor = shadow_actor(&objtable[i]);
		if (actor) draw_ground_contact(i, actor);
	}
}
