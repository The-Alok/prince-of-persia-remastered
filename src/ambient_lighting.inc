// SPDX-License-Identifier: GPL-3.0-or-later
// Sample static room lighting every eight physical pixels. The final extra
// row and column let us interpolate all the way to the viewport edges.
enum { LIGHT_STEP=8, GRID_W=LIGHT_W/LIGHT_STEP+1, GRID_H=LIGHT_H/LIGHT_STEP+1 };
static byte ambient_grid[GRID_H][GRID_W];

enum { OPEN_SPACE, PLATFORM, MASONRY, BALCONY };
static byte light_shape(int room,int col,int row) {
	if (room<1 || room>ROOMCOUNT) return OPEN_SPACE;
	int index=(room-1)*30+row*10+col;
	byte tile=level.fg[index]&31,mod=level.bg[index];
	resolve_tile_appearance(&tile,&mod);
	if (tile==tiles_20_wall) return MASONRY;
	if (tile==tiles_23_balcony_left || tile==tiles_24_balcony_right) return BALCONY;
	return tile_is_floor(tile)?PLATFORM:OPEN_SPACE;
}

static void prepare_ambient(bool palace) {
	// Include the platform above the viewport and side walls across seams.
	// Compare silhouettes rather than animation frames. Opening a hole in
	// the floor invalidates the field, but moving flames and actors do not.
	static byte previous[4][12];
	static int previous_theme=-1;
	byte shape[4][12]={{0}};
	const link_type *links=&level.roomlinks[drawn_room-1];
	for (int col=0;col<10;col++) shape[0][col+1]=light_shape(links->up,col,2);
	for (int row=0;row<3;row++) {
		shape[row+1][0]=light_shape(links->left,9,row);
		shape[row+1][11]=light_shape(links->right,0,row);
		for (int col=0;col<10;col++) shape[row+1][col+1]=light_shape(drawn_room,col,row);
	}
	if (previous_theme==palace && !memcmp(previous,shape,sizeof(shape))) return;
	memcpy(previous,shape,sizeof(shape));
	previous_theme=palace;

	// A platform shades the space below it. Walls deepen adjoining corners.
	// Use the strongest shadow so long runs of stones have no tile seams.
	for (int j=0;j<GRID_H;j++) for (int i=0;i<GRID_W;i++) {
		int x=i*LIGHT_STEP,y=j*LIGHT_STEP;
		int shade=0,window=0;
		for (int row=-1;row<3;row++) for (int col=-1;col<=10;col++) {
			byte kind=shape[row+1][col+1];
			if (!kind) continue;
			// Tiles span 32x63 logical pixels. The floor front is at
			// logical y=63 in each row, below the visible walking surface.
			int dx=abs(x-(col*64+32)),dy=y-(row+1)*126;
			int edge=MAX(0,dx-32);
			if (dy>=-8 && dy<72) {
				int depth=dy<0 ? -dy*8 : dy;
				shade=MAX(shade,42-depth*2/3-edge);
			}
			if (kind==MASONRY) {
				int vertical=MAX(0,abs(dy+63)-63);
				shade=MAX(shade,31-edge/2-vertical/2);
			} else if (kind==BALCONY && palace) {
				int height=dy+74;
				window=MAX(window,33-(dx*dx+height*height)/840);
			}
		}
		int sky=palace ? 105-x/24-y/18+window : 93-y/20;
		ambient_grid[j][i]=MAX(0,MIN(128,sky-shade));
	}
}

static void apply_ambient(byte *p,int x,int y,bool palace,int torch) {
	int u=x%LIGHT_STEP,v=y%LIGHT_STEP;
	const byte *a=&ambient_grid[y/LIGHT_STEP][x/LIGHT_STEP],*b=&ambient_grid[y/LIGHT_STEP+1][x/LIGHT_STEP];
	int top=a[0]*(LIGHT_STEP-u)+a[1]*u;
	int bottom=b[0]*(LIGHT_STEP-u)+b[1]*u;
	int light=(top*(LIGHT_STEP-v)+bottom*v+32)/64;
	// Ease out the shade close to a lit flame before adding its warm core.
	light+=((128-light)*torch)>>7;
	if (palace) {
		int shadow=MAX(0,67-light);
		p[0]=(p[0]*(256-shadow)+(255-p[0])*light/4+128)>>8;
		p[1]=(p[1]*(256-shadow)+(255-p[1])*light/8+128)>>8;
		p[2]=(p[2]*(240-shadow)+128)>>8;
	} else {
		// Preserve contrast in the darkest recesses with cool reflected light.
		p[0]=(p[0]*MIN(256,136+light)+128)>>8;
		p[1]=(p[1]*MIN(256,155+light)+(255-p[1])*light/20+128)>>8;
		p[2]=(p[2]*MIN(256,171+light)+(255-p[2])*light/7+128)>>8;
	}
}
