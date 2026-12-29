// SPDX-License-Identifier: GPL-3.0-or-later
// The map is a schematic drawn directly on the 640x400 menu surface.
// Only visited rooms participate in layout, including the scale calculation.
typedef struct { int x,y; bool placed; } MapCell;
static const int map_dx[]={-1,1,0,0}, map_dy[]={0,0,-1,1};

static bool known_room(int room) {
	return room>=1 && room<=ROOMCOUNT && (explored.rooms[room-1]&MAP_VISITED);
}

static int map_layout(MapCell *cells) {
	int count=0,right=-2;
	// Follow known links from the current room. A teleport or an unusual
	// level can leave isolated groups. Give each group its own columns.
	for (int seed=0;seed<=ROOMCOUNT;seed++) {
		int root=seed?seed:Kid.room;
		if (!known_room(root) || cells[root].placed) continue;
		int queue[ROOMCOUNT]={root}, n=1, lo=0,hi=0;
		cells[root]=(MapCell){0,0,true};
		for (int i=0;i<n;i++) {
			int r=queue[i];
			for (int d=0;d<4;d++) {
				int to=map_neighbor(r,d);
				if (!known_room(to) || cells[to].placed) continue;
				int x=cells[r].x+map_dx[d],y=cells[r].y+map_dy[d];
				bool collision=false;
				for (int j=0;j<n;j++)
					if (cells[queue[j]].x==x && cells[queue[j]].y==y) collision=true;
				if (collision) continue;
				cells[to]=(MapCell){x,y,true};
				queue[n++]=to;
				lo=MIN(lo,x);
				hi=MAX(hi,x);
			}
		}
		for (int i=0;i<n;i++) cells[queue[i]].x+=right+2-lo;
		right+=2+hi-lo;
		count+=n;
	}
	return count;
}

static void map_room(int room,int x,int y,int w,int h) {
	bool here=room==Kid.room;
	int border=here && h>16?2:1;
	paint(x,y,w,h,here?GOLD:0x566b88);
	paint(x+border,y+border,w-2*border,h-2*border,here?0x382e28:0x162640);
	int inset=border+1;
	x+=inset; y+=inset; w-=2*inset; h-=2*inset;
	if (w>=10 && h>=6) {
		// Show silhouettes only. No guards, items, plates or trap markers.
		for (int i=0;i<30;i++) {
			int tile=level.fg[(room-1)*30+i]&31;
			int col=i%10,row=i/10;
			int l=col*w/10,r=(col+1)*w/10,t=row*h/3,b=(row+1)*h/3;
			if (tile==tiles_20_wall) paint(x+l,y+t,r-l,b-t,here?0x896441:0x435878);
			else if (tile_is_floor(tile)) {
				int thickness=MAX(1,h/23);
				paint(x+l,y+b-thickness,r-l,thickness,here?0xc19660:0x8da3bf);
			}
		}
	}
	if (here) {
		int col=MAX(0,MIN(9,Kid.curr_col)),row=MAX(0,MIN(2,Kid.curr_row));
		int radius=MAX(1,MIN(5,h/9));
		int px=x+MAX(radius,MIN(w-radius-1,(2*col+1)*w/20));
		int py=y+MAX(radius,MIN(h-radius-1,(2*row+1)*h/6));
		diamond(px,py,radius,GOLD);
	}
}

static void draw_map(void) {
	MapCell cells[ROOMCOUNT+1]={0};
	int count=map_layout(cells);
	char text[72];
	paint(0,0,640,400,NAVY);
	rect_type back={6,12,25,64},zoom={181,72,200,151};
	bool hover=have_mouse_input && is_mouse_over_rect(&back);
	if (hover && mouse_clicked) drawn_menu=0;
	caption(30,30,UI_BOLD,hover?IVORY:GOLD,"< Back",false);
	caption(320,30,UI_TITLE,IVORY,"Exploration map",true);
	snprintf(text,sizeof(text),"Level %d",current_level);
	caption(566,30,UI_BOLD,GOLD,text,true);
	paint(24,58,592,1,RULE);
	int left=0,right=0,top=0,bottom=0;
	for (int r=1;r<=ROOMCOUNT;r++) if (cells[r].placed) {
		right=MAX(right,cells[r].x);
		top=MIN(top,cells[r].y);
		bottom=MAX(bottom,cells[r].y);
	}
	int cx=cells[Kid.room].x,cy=cells[Kid.room].y;
	bool can_zoom=cx-left>1 || right-cx>1 || cy-top>1 || bottom-cy>1;
	if (can_zoom && (pressed_enter || (mouse_clicked && is_mouse_over_rect(&zoom))))
		map_closeup=!map_closeup;
	if (map_closeup && can_zoom) {
		left=MAX(left,cx-1);right=MIN(right,cx+1);
		top=MAX(top,cy-1);bottom=MIN(bottom,cy+1);
	}
	int cols=right-left+1,rows=bottom-top+1;
	int dx=MIN(220,MIN(584/cols,(232/rows)*5/3)),dy=dx*3/5;
	int gap=MAX(2,MIN(12,dx/6));
	int w=dx-gap,h=dy-gap;
	int x0=320-(cols*dx-gap)/2,y0=184-(rows*dy-gap)/2;
	for (int r=1;r<=ROOMCOUNT;r++) {
		MapCell c=cells[r];
		if (!c.placed || c.x<left || c.x>right || c.y<top || c.y>bottom) continue;
		int x=x0+(c.x-left)*dx,y=y0+(c.y-top)*dy;
		map_room(r,x,y,w,h);
		for (int d=0;d<4;d++) {
			if (!(explored.rooms[r-1]&(1<<d))) continue;
			int to=map_neighbor(r,d);
			if (!known_room(to)) continue;
			MapCell a=cells[to];
			if (a.x!=c.x+map_dx[d] || a.y!=c.y+map_dy[d] ||
			    a.x<left || a.x>right || a.y<top || a.y>bottom) continue;
			if (d<2) paint(d?x+w:x-gap,y+h/2-1,gap,2,0x67cbb9);
			else paint(x+w/2-1,d==3?y+h:y-gap,2,gap,0x67cbb9);
		}
	}
	paint(24,311,592,1,RULE);
	diamond(48,336,5,GOLD);
	caption(63,336,UI_SMALL,IVORY,"You are here",false);
	paint(235,335,20,2,0x67cbb9);
	caption(266,336,UI_SMALL,IVORY,"Route taken",false);
	snprintf(text,sizeof(text),"%d room%s visited",count,count==1?"":"s");
	caption(527,336,UI_SMALL,MUTED,text,true);
	paint(0,362,640,38,PANEL);
	if (can_zoom) {
		const char *action=map_closeup?"Overview":"Nearby";
		snprintf(text,sizeof(text),"Enter   %s      Esc   Back      M   Resume",action);
		caption(320,381,UI_SMALL,GOLD,pad_hint(text,action),true);
	} else {
		if (is_joyst_mode) snprintf(text,sizeof(text),"%s   Back",pad_label(sdl_controller_,EAST));
		else SDL_strlcpy(text,"Esc   Back      M   Resume",sizeof(text));
		caption(320,381,UI_SMALL,GOLD,text,true);
	}
}
