/* Graphics pack browser for launcher.c. SDL logical coordinates are local to
 * this window. Preview captures never go through the game renderer.
 * SPDX-License-Identifier: GPL-3.0-or-later */
enum { MW=960, MH=760, MAC=0, DOS=1, SANDS=5, PLAY_PAGE=1, PACK_PAGE=2, UPDATE_PAGE=3 };
enum { SMALL, BOLD, BODY, TITLE_FONT };
static const SDL_Color navy={12,20,37,255}, panel={16,26,45,255}, rule={49,64,90,255},
    amber={239,188,103,255}, soft={169,184,208,255}, mint={115,218,180,255}, cream={255,241,213,255};
static const SDL_Rect play_tab={644,0,90,84}, packs_tab={748,0,184,84},
    primary={705,641,223,46}, secondary={594,641,102,46}, skip_box={24,708,237,48},
    setup_packs={282,481,234,44};
/* Dungeon and palace captures follow the shared catalog order, then the royal hall. */
static const char *previews[]={
    "gameplay-level1-mac.png","gameplay-mac.png",
    "dos-dungeon.png","dos-palace.png",
    "crimson-dungeon.png","crimson-palace.png",
    "emerald-dungeon.png","emerald-palace.png",
    "midnight-dungeon.png","midnight-palace.png",
    "sands-dungeon.png","sands-palace.png","sands-hall.png"
};
static const char *scene_titles[]={"Dungeon","Palace","Royal hall"};

static SDL_Surface *ui_image(Launcher *a,const char *name) {
    char *path=NULL;
    if (SDL_asprintf(&path,"%sdoc/images/%s",a->base,name)<0) return NULL;
    SDL_Surface *s=IMG_Load(path);
    SDL_free(path);
    return s;
}

static void open_art(Launcher *a) {
    if (a->art_loaded) return;
    a->art_loaded=1;
    /* Render the UI at its design size first. Independent subpixel rounding of
     * hundreds of glyphs otherwise breaks the wordmark on smaller displays. */
    a->canvas=SDL_CreateTexture(a->renderer,SDL_PIXELFORMAT_RGBA8888,SDL_TEXTUREACCESS_TARGET,MW,MH);
#if SDL_VERSION_ATLEAST(2,0,12)
    if(a->canvas) SDL_SetTextureScaleMode(a->canvas,SDL_ScaleModeLinear);
#endif
    SDL_Surface *source=ui_image(a,"launcher-type.png");
    SDL_Surface *font=source?SDL_ConvertSurfaceFormat(source,SDL_PIXELFORMAT_RGBA32,0):NULL;
    SDL_FreeSurface(source);
    if (font && font->w==1024 && font->h==480) {
        for(int f=0;f<4;f++) for(int i=0;i<95;i++) {
            Uint8 *metric=(Uint8*)font->pixels+(40*(3*f+i/32)+39)*font->pitch+4*32*(i%32);
            a->advance[f][i]=metric[0];
            metric[3]=0;
        }
        a->font=SDL_CreateTextureFromSurface(a->renderer,font);
    }
    SDL_FreeSurface(font);
    for (size_t i=0;i<SDL_arraysize(previews);i++) {
        SDL_Surface *s=ui_image(a,previews[i]);
        if (!s) continue;
        a->pictures[i]=SDL_CreateTextureFromSurface(a->renderer,s);
        SDL_FreeSurface(s);
#if SDL_VERSION_ATLEAST(2,0,12)
        if (a->pictures[i]) SDL_SetTextureScaleMode(a->pictures[i],SDL_ScaleModeLinear);
#endif
    }
}

static int width(Launcher *a,int f,const char *s) {
    if (!a->font) return (int)strlen(s)*(f==TITLE_FONT?12:6);
    int w=0;
    for(;*s;s++) if(*s>=32 && *s<=126) w+=a->advance[f][*s-32];
    return w;
}
static void label(Launcher *a,int x,int center,int f,SDL_Color color,const char *s) {
    if (!a->font) {text(a->renderer,x,center-(f==TITLE_FONT?7:4),f==TITLE_FONT?2:1,s,color);return;}
    SDL_SetTextureColorMod(a->font,color.r,color.g,color.b);
    for(;*s;s++) {
        int i=(unsigned char)*s-32;
        if(i<0 || i>=95) continue;
        SDL_Rect src={32*(i%32),40*(3*f+i/32),32,39},dst={x,center-(f==TITLE_FONT?18:9),32,39};
        SDL_RenderCopy(a->renderer,a->font,&src,&dst);
        x+=a->advance[f][i];
    }
}
static void centered(Launcher *a,SDL_Rect r,int font,SDL_Color c,const char *s) {
    label(a,r.x+(r.w-width(a,font,s))/2,r.y+r.h/2,font,c,s);
}
static void border(SDL_Renderer *r,SDL_Rect box,SDL_Color c) {
    SDL_SetRenderDrawColor(r,c.r,c.g,c.b,255); SDL_RenderDrawRect(r,&box);
}
static void line(SDL_Renderer *r,int x,int y,int u,int v,SDL_Color c) {
    SDL_SetRenderDrawColor(r,c.r,c.g,c.b,255); SDL_RenderDrawLine(r,x,y,u,v);
}
static void checkmark(SDL_Renderer *r,int x,int y,SDL_Color c) {
    for(int d=0;d<2;d++) {
        line(r,x,y+d,x+4,y+4+d,c); line(r,x+4,y+4+d,x+11,y-4+d,c);
    }
}

static void scene(Launcher *a,int i,int n,SDL_Rect r,int thumb) {
    int atlas=i*2+n;
    SDL_Rect crop={0,0,640,400};
    if(thumb) {
        crop.x+=15;crop.y+=105;crop.w=215;crop.h=175;
    }
    if(a->pictures[atlas]) SDL_RenderCopy(a->renderer,a->pictures[atlas],&crop,&r);
    else if(!thumb) centered(a,r,BODY,soft,"Preview unavailable");
}

static int first_ready(Launcher *a) {
    for(int i=0;i<PACK_COUNT;i++) if(a->installed[i]==1) return i;
    return -1;
}

static void update_source(Launcher *a,int i,int replace);
static void scan_packs(Launcher *a) {
    for(int i=0;i<PACK_COUNT;i++) {
        a->installed[i]=i==MAC?mac_import_pack_status(a->paths[i]):pack_file_status(a->paths[i]);
        a->backup[i]=(i==MAC?mac_import_pack_status(a->disabled[i]):pack_file_status(a->disabled[i]))==1;
    }
    a->ready=a->installed[MAC]==1;
    if(a->active<0 || a->installed[a->active]!=1) a->active=first_ready(a);
    pack_source(&a->install,a->base,candidate_paks[a->selected].id);
    update_source(a,a->selected,0);
}

static void preferences(Launcher *a) {
    char buf[96]={0};
    SDL_RWops *f=SDL_RWFromFile(a->prefs,"rb");
    if(!f) return;
    SDL_RWread(f,buf,1,sizeof(buf)-1); SDL_RWclose(f);
    char name[32]; int skip;
    if(sscanf(buf,"%31s %d",name,&skip)!=2) return;
    for(int i=0;i<PACK_COUNT;i++) if(!strcmp(name,candidate_paks[i].id) && a->installed[i]==1) {
        a->active=i;a->skip=skip==1;a->saved_choice=1;break;
    }
}

static int save_choice(Launcher *a,int i,int skip) {
    if(i<0 || a->installed[i]!=1) return 0;
    char buf[96];
    int n=SDL_snprintf(buf,sizeof(buf),"%s %d\n",candidate_paks[i].id,skip);
    if(!launcher_save_file(a->prefs,buf,(size_t)n,1)) {
        SDL_strlcpy(a->notice,"Cannot save settings. Check permissions.",sizeof(a->notice));
        return 0;
    }
    a->active=i;a->skip=skip;a->notice[0]=0;
    return 1;
}

static void select_pack(Launcher *a,int i) {
    pack_source(&a->install,a->base,candidate_paks[i].id);
    update_source(a,i,0);
    a->selected=i;a->confirm=0;a->notice[0]=0;
    if(i!=SANDS && a->scene==2) a->scene=0;
}
static void page(Launcher *a,int p) {
    int resize=(a->page==0 && p!=0 && !a->art_loaded);
    if(p==UPDATE_PAGE)a->updates.row=0;
    a->page=p; a->confirm=0; a->notice[0]=0;
    if(p) open_art(a);
    if(resize) {
        int w,h;
        SDL_GetWindowSize(a->window,&w,&h);
        if(w==W && h==H) {
            SDL_Rect usable;
            int height=MH;
            if(!SDL_GetDisplayUsableBounds(0,&usable) && usable.h>400)
                height=SDL_min(MH,usable.h-60);
            SDL_SetWindowSize(a->window,height*MW/MH,height);
            SDL_SetWindowPosition(a->window,SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED);
        }
    }
    SDL_RenderSetLogicalSize(a->renderer,p?MW:W,p?MH:H);
}

static int rows(Launcher *a,int *list) {
    int n=0;
    if(a->installed[SANDS]!=1) list[n++]=SANDS;
    for(int i=0;i<PACK_COUNT;i++) if(i!=SANDS && i!=DOS && a->installed[i]!=1) list[n++]=i;
    for(int i=0;i<PACK_COUNT;i++) if(a->installed[i]==1) list[n++]=i;
    return n;
}
static int available_count(Launcher *a) {
    int n=0;
    for(int i=0;i<PACK_COUNT;i++) if(i!=DOS && a->installed[i]!=1) n++;
    return n;
}
static SDL_Rect item_box(Launcher *a,int k) {
    int n=available_count(a);
    return (SDL_Rect){14,134+66*k+(n && k>=n?48:0),260,62};
}
static SDL_Rect scene_box(int i,int n,int page_id) {
    int x=(page_id==PLAY_PAGE?480:622)-(i==SANDS?189:126);
    return (SDL_Rect){x+n*126,576,124,46};
}

typedef enum { NO_ACTION, LAUNCH, USE, CANCEL, INSTALL, RESTORE, REMOVE, SETUP, OTHER } Action;
static Action main_action(Launcher *a,int i,const char **title) {
    if(a->transfer) {
        if(SDL_AtomicGet(&a->install.percent)>=97){*title="Finishing...";return NO_ACTION;}
        *title="Cancel";return CANCEL;
    }
    if(a->confirm) {*title="Remove";return REMOVE;}
    if(i<0) {*title="Graphics packs";return OTHER;}
    if(a->installed[i]==1) {
        if(i==a->active){*title="Play game";return LAUNCH;}
        *title="Use this pack";return USE;
    }
    if(a->installed[i]<0){*title="Invalid pack";return NO_ACTION;}
    if(a->backup[i]){*title="Restore pack";return RESTORE;}
    if(!a->install.download){*title="Unavailable";return NO_ACTION;}
    if(!a->install.download->path && !a->ready){*title="Import Macintosh Classic";return SETUP;}
    if(a->install.local){*title="Install local file";return INSTALL;}
    if(a->install.url[0]){*title="Download & install";return INSTALL;}
    *title="Check for file";return OTHER;
}
static int removable(Launcher *a,int i) {
    return i>=0 && i!=DOS && a->installed[i]==1 && a->active!=i && !a->backup[i];
}

static SDL_Rect action_box(Launcher *a) {
    SDL_Rect b=primary;
    if(a->page==PLAY_PAGE) b.x-=142;
    return b;
}

static const SDL_Rect resume_box={176,641,265,46};

// Match get_writable_file_path for the original campaign only.
static void scan_manual_slots(Launcher *a) {
    const char *dir=getenv("SDLPOP_SAVE_PATH");
    if(!dir || !*dir) dir=a->base;
#ifndef _WIN32
    char folder[PATH_CAP];
    const char *home=getenv("HOME");
    if(dir==a->base && home && *home) {
        SDL_snprintf(folder,sizeof(folder),"%s/." POP_DIR_NAME,home);
        dir=folder;
    }
#endif
    uint32_t newest=0;
    SaveSlot record;
    for(int i=1;i<=AUTO_SLOT;i++) {
        char path[PATH_CAP];
        SDL_snprintf(path,sizeof(path),"%s/" SLOT_NAME,dir,i);
        if(slot_read(path,&record)==1 && record.sequence>newest) {
            newest=record.sequence;
            a->latest_slot=i;
            a->latest_level=record.level_no;
        }
    }
}

#include "launcher_updates.inc"

static void draw_manager(Launcher *a) {
    SDL_Renderer *r=a->renderer;
    int library=a->page==PACK_PAGE, i=library?a->selected:a->active, x=library?318:176;
    int n=i!=SANDS && a->scene==2?0:a->scene;
    char buf[112];
    fill(r,(SDL_Rect){0,0,MW,MH},navy);
    fill(r,(SDL_Rect){0,0,MW,84},panel);
    fill(r,(SDL_Rect){0,0,MW,3},amber);
    fill(r,(SDL_Rect){0,83,MW,1},rule);
    for(int d=0;d<2;d++){
        int k=30+4*d;
        line(r,k,62,k,38,amber);line(r,98-k,62,98-k,38,amber);
        line(r,k,38,k+4,30+d*4,amber);line(r,98-k,38,94-k,30+d*4,amber);
        line(r,k+4,30+d*4,49,19+d*6,amber);line(r,94-k,30+d*4,49,19+d*6,amber);
        line(r,28,62+d*4,70,62+d*4,amber);
    }
    line(r,41,35,57,35,amber);line(r,41,56,57,56,amber);
    line(r,43,36,55,55,amber);line(r,55,36,43,55,amber);
    text(r,84,24,3,"PRINCE OF PERSIA",ink);
    text(r,85,53,2,"REMASTERED",amber);
    int updates[PACK_COUNT+1],total=pending(a,updates);
    int on_updates=a->page==UPDATE_PAGE;
    SDL_snprintf(buf,sizeof(buf),total?"Updates  (%d)":"Updates",total);
    centered(a,updates_tab,BOLD,total || on_updates?amber:soft,buf);
    if(total)fill(r,(SDL_Rect){updates_tab.x+31,39,7,7},mint);
    centered(a,play_tab,BOLD,a->page==PLAY_PAGE?amber:soft,"Play");
    centered(a,packs_tab,BOLD,library?amber:soft,"Graphics Packs");
    SDL_Rect tab=on_updates?updates_tab:library?packs_tab:play_tab;
    fill(r,(SDL_Rect){tab.x,81,tab.w,3},amber);
    if(on_updates){draw_updates(a);return;}
    if(library) {
        fill(r,(SDL_Rect){0,84,288,622},panel);
        line(r,287,84,287,706,rule);
        int list[PACK_COUNT],count=rows(a,list),offer=available_count(a);
        if(offer){label(a,24,111,SMALL,soft,"AVAILABLE");line(r,118,111,264,111,rule);}
        int cy=offer?159+66*offer:111;
        SDL_snprintf(buf,sizeof(buf),"INSTALLED   %d",count-offer);
        label(a,24,cy,SMALL,soft,buf);line(r,142,cy,264,cy,rule);
        for(int k=0;k<count;k++) {
            int p=list[k];SDL_Rect b=item_box(a,k);
            if(i==p) {
                fill(r,b,(SDL_Color){41,39,50,255});border(r,b,(SDL_Color){163,122,66,255});
                fill(r,(SDL_Rect){b.x,b.y,3,b.h},amber);
                line(r,254,b.y+27,258,b.y+31,amber);line(r,258,b.y+31,254,b.y+35,amber);
            } else if(inside(a->mx,a->my,b)) fill(r,b,(SDL_Color){32,46,68,255});
            SDL_Rect thumb={26,b.y+10,52,42};
            scene(a,p,0,thumb,1); border(r,thumb,rule);
            int active=p==a->active;
            SDL_Color c=p==i?amber:ink;
            int update=a->installed[p]==1 && a->updates.packs[p].previous[0];
            label(a,90,b.y+(active || update?21:31),BOLD,c,candidate_paks[p].name);
            if(active) {
                int y=b.y+43;
                checkmark(r,90,y,mint);label(a,108,y,SMALL,mint,update?"Active   /   Update":"Active");
            } else if(update)label(a,90,b.y+43,SMALL,amber,"Update available");
        }
    }
    if(!a->ready && !a->transfer) {
        SDL_Rect import_button={22,622,244,48};
        if(library) {
            border(r,import_button,rule);
            centered(a,import_button,SMALL,amber,"Macintosh Classic setup");
        }
    }
    if(i>=0) {
        label(a,x,121,TITLE_FONT,cream,candidate_paks[i].name);
        const char *desc=i==DOS?"320 x 200    /    Included with the game":
            i==MAC || i==SANDS?"640 x 400    /    Native artwork":"320 x 200    /    SNES artwork";
        if(library && a->installed[i]==0 && a->install.download && !a->backup[i]) {
            const PackDownload *d=a->install.download;
            SDL_snprintf(buf,sizeof(buf),"%s    /    %.2f MiB %s    /    %.2f MiB on disk",
                i==MAC || i==SANDS?"640 x 400":"320 x 200",d->size/1048576.0,
                a->install.local?"local file":"download",d->output_size/1048576.0);
            desc=buf;
        }
        label(a,x,153,SMALL,soft,library?desc:"Selected for your next game");
        SDL_Rect frame={x,184,608,380};
        border(r,(SDL_Rect){x-4,180,616,388},(SDL_Color){158,123,78,255});
        scene(a,i,n,frame,0);
        for(int h=0;h<2;h++) for(int v=0;v<2;v++) {
            int u=x-5+h*615,y=179+v*387;
            fill(r,(SDL_Rect){u-12*h,y,15,3},amber);fill(r,(SDL_Rect){u,y-12*v,3,15},amber);
        }
        for(int j=0;j<(i==SANDS?3:2);j++) {
            SDL_Rect box=scene_box(i,j,a->page);
            SDL_Color c=j==n?amber:soft;
            if(inside(a->mx,a->my,box)) c=ink;
            int dx=box.x+(box.w-width(a,SMALL,scene_titles[j]))/2-10;
            for(int t=-4;t<=4;t++) {
                int l=4-abs(t);
                line(r,dx-l,599+t,dx+(j==n?l:-l),599+t,c);
                line(r,dx+l,599+t,dx+l,599+t,c);
            }
            label(a,dx+14,599,SMALL,c,scene_titles[j]);
        }
    } else centered(a,(SDL_Rect){0,188,MW,300},BODY,soft,"No installed graphics. Choose a pack to get started.");
    line(r,x-4,624,x+611,624,rule);
    const char *title;
    Action action=main_action(a,i,&title);
    const char *msg=NULL;
    if(a->transfer) {
        int pct=SDL_AtomicGet(&a->install.percent);
        SDL_snprintf(buf,sizeof(buf),"%s   %d%%",pct>=97?"Verifying":a->install.local?"Installing":"Downloading",pct);
        label(a,x,652,BODY,ink,buf);
        fill(r,(SDL_Rect){x,675,300,5},rule);fill(r,(SDL_Rect){x,675,3*pct,5},amber);
    } else if(!library && action==LAUNCH && a->latest_slot) {
        SDL_snprintf(buf,sizeof(buf),"Continue (%s)    /    Level %d",a->pad?pad_label(a->pad,WEST):"C",a->latest_level);
        border(r,resume_box,inside(a->mx,a->my,resume_box)?cream:amber);
        centered(a,resume_box,BOLD,amber,buf);
    } else if(a->notice[0]) label(a,x,664,SMALL,amber,a->notice);
    else if(a->confirm) label(a,x,664,SMALL,ink,"Remove and keep a local backup?");
    else if(action==OTHER && i>=0) {
        label(a,x,652,SMALL,soft,"No download source configured.");
        label(a,x,674,SMALL,ink,"Place sands-time.ppr beside the launcher.");
    } else if(action==NO_ACTION) label(a,x,664,SMALL,red,"Damaged pack. Move it out of data first.");
    else if(action==SETUP) label(a,x,664,SMALL,soft,"Requires Macintosh Classic.");
    else {
        msg=action==RESTORE?"Local backup available":action==INSTALL?(a->install.local?"Local file ready":"Available on Cloudflare"):
            action==LAUNCH?"Ready to play":action==USE?"Installed":"Select a pack";
        checkmark(r,x,664,mint);label(a,x+20,664,BODY,ink,msg);
    }
    if(removable(a,i)) {
        SDL_snprintf(buf,sizeof(buf),"%s%s%s",a->pad?pad_label(a->pad,WEST):"",a->pad?" ":"",a->confirm?"Cancel":"Remove");
        centered(a,secondary,SMALL,inside(a->mx,a->my,secondary)?amber:soft,buf);
    }
    SDL_Color button_color=action==NO_ACTION?rule:inside(a->mx,a->my,action_box(a))?(SDL_Color){255,215,142,255}:amber;
    fill(r,action_box(a),button_color);
    centered(a,action_box(a),BOLD,action==NO_ACTION?soft:navy,title);
    fill(r,(SDL_Rect){0,706,MW,54},(SDL_Color){10,18,33,255});
    line(r,0,706,MW,706,rule);
    border(r,(SDL_Rect){31,725,16,16},soft);
    if(a->skip) checkmark(r,33,733,amber);
    label(a,57,733,SMALL,soft,"Skip launcher next time");
    if(a->pad) {
        SDL_snprintf(buf,sizeof(buf),"%s Select    %s Back    %s/%s Tabs    %s Skip%s",
            pad_label(a->pad,SOUTH),pad_label(a->pad,EAST),pad_label(a->pad,LB),pad_label(a->pad,RB),
            pad_label(a->pad,NORTH),library && !a->ready?"    Start Setup":"");
        label(a,305,733,SMALL,amber,buf);
    } else if(total)label(a,510,733,BOLD,amber,"Update available    /    Press U to view");
    else label(a,556,733,SMALL,soft,"Hold Shift at startup to reopen the launcher");
}

static void start_install(Launcher *a) {
    PackInstall *job=&a->install;
    SDL_AtomicSet(&job->cancel,0);SDL_AtomicSet(&job->done,0);SDL_AtomicSet(&job->percent,0);
    job->success=0;job->message[0]=0;
    job->base=job->download->path?a->paths[DOS]:a->pack;
    job->output=a->paths[a->selected];
    a->transfer=SDL_CreateThread(pack_install_worker,"Art install",job);
    if(!a->transfer) SDL_strlcpy(a->notice,"Cannot start installation.",sizeof(a->notice));
}

static void finish_install(Launcher *a) {
    SDL_WaitThread(a->transfer,NULL);a->transfer=NULL;
    int updating=a->install.previous_sha!=NULL;
    if(updating && a->install.success) a->updates.packs[a->selected].previous[0]=0;
    a->updates.row=0;
    scan_packs(a);
    SDL_strlcpy(a->notice,a->install.success && updating?"Pack updated.":a->install.success?"Pack installed.":a->install.message,sizeof(a->notice));
}

/* Return one when the caller should launch the active selection. */
static int manager_click(Launcher *a,int x,int y) {
    if(!a->transfer && !a->updates.busy){
        int list[PACK_COUNT+1];
        if(inside(x,y,updates_tab) || (!a->pad && a->page!=UPDATE_PAGE &&
           pending(a,list) && inside(x,y,(SDL_Rect){500,708,440,48}))){
            page(a,UPDATE_PAGE);return 0;
        }
    }
    if(a->page==UPDATE_PAGE){
        if(!a->transfer && !a->updates.busy && inside(x,y,play_tab))page(a,PLAY_PAGE);
        else if(!a->transfer && !a->updates.busy && inside(x,y,packs_tab))page(a,PACK_PAGE);
        else update_action(a,x,y,0);
        return 0;
    }
    int i=a->page==PLAY_PAGE?a->active:a->selected;
    if(a->transfer) {
        if(inside(x,y,action_box(a)) && SDL_AtomicGet(&a->install.percent)<97) SDL_AtomicSet(&a->install.cancel,1);
        return 0;
    }
    const char *caption;
    if(a->page==PLAY_PAGE && a->latest_slot && inside(x,y,resume_box) && main_action(a,i,&caption)==LAUNCH) {
        a->resume=1;
        return 1;
    }
    if(!a->ready && a->page==PACK_PAGE && inside(x,y,(SDL_Rect){22,622,244,48})) page(a,0);
    else if(inside(x,y,play_tab)) page(a,PLAY_PAGE);
    else if(inside(x,y,packs_tab)) page(a,PACK_PAGE);
    else if(inside(x,y,skip_box)) save_choice(a,a->active,!a->skip);
    else if(inside(x,y,secondary) && removable(a,i)) {
        a->confirm=!a->confirm;a->notice[0]=0;
    } else if(inside(x,y,action_box(a))) {
        const char *title;
        switch(main_action(a,i,&title)) {
        case LAUNCH: return 1;
        case USE: save_choice(a,i,a->skip);break;
        case CANCEL: break;
        case SETUP: page(a,0);break;
        case INSTALL: start_install(a);break;
        case OTHER:
            scan_packs(a);page(a,PACK_PAGE);
            if(!a->install.local && !a->install.url[0]) SDL_strlcpy(a->notice,"No sands-time.ppr found beside the launcher.",sizeof(a->notice));
            break;
        case REMOVE:
        case RESTORE: {
            int remove=a->confirm;
            int ok=remove?pack_move_aside(a->paths[i],a->disabled[i]):pack_move_aside(a->disabled[i],a->paths[i]);
            a->confirm=0;
            scan_packs(a);
            SDL_strlcpy(a->notice,ok?(remove?"Backup saved.":"Restored."):"Could not move file. Check permissions.",sizeof(a->notice));
            break;
        }
        case NO_ACTION: break;
        }
    } else {
        if(a->page==PACK_PAGE) {
            int list[PACK_COUNT],count=rows(a,list);
            for(int k=0;k<count;k++) if(inside(x,y,item_box(a,k))) select_pack(a,list[k]);
        }
        for(int j=0;j<(i==SANDS?3:2);j++) if(inside(x,y,scene_box(i,j,a->page))) a->scene=j;
    }
    return 0;
}

static int manager_key(Launcher *a,SDL_Keycode key) {
    if(a->page==UPDATE_PAGE){update_action(a,-1,-1,key);return 0;}
    if(!a->transfer && key==SDLK_u){page(a,UPDATE_PAGE);return 0;}
    if(key==SDLK_ESCAPE) {
        if(a->transfer) {if(SDL_AtomicGet(&a->install.percent)<97) SDL_AtomicSet(&a->install.cancel,1);}
        else if(a->confirm) a->confirm=0;
        else if(a->page==PACK_PAGE) page(a,a->active>=0?PLAY_PAGE:0);
        else a->running=0;
    } else if(!a->transfer) {
        if(key==SDLK_c && a->page==PLAY_PAGE && a->latest_slot)
            return manager_click(a,resume_box.x,resume_box.y);
        if(key==SDLK_RETURN || key==SDLK_KP_ENTER) return manager_click(a,action_box(a).x,primary.y);
        if(key==SDLK_DELETE && a->page==PACK_PAGE && removable(a,a->selected))
            manager_click(a,secondary.x,secondary.y);
        if(key==SDLK_TAB) page(a,a->page==PLAY_PAGE?PACK_PAGE:UPDATE_PAGE);
        if(key==SDLK_LEFT || key==SDLK_RIGHT) {
            int total=(a->page==PLAY_PAGE?a->active:a->selected)==SANDS?3:2;
            a->scene=(a->scene+(key==SDLK_LEFT?total-1:1))%total;
        }
        if(a->page==PACK_PAGE && (key==SDLK_UP||key==SDLK_DOWN)) {
            int list[PACK_COUNT],count=rows(a,list);
            for(int k=0;k<count;k++) if(list[k]==a->selected) {
                select_pack(a,list[(k+(key==SDLK_UP?count-1:1))%count]);break;
            }
        }
    }
    return 0;
}
