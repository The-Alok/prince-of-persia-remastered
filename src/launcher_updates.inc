/* SPDX-License-Identifier: GPL-3.0-or-later
 * Child stdout carries status only. Closing stdin before the final handshake
 * cancels the download. Never wait for a network operation on the SDL loop. */
static const SDL_Rect updates_tab={414,0,213,84}, check_box={706,110,220,44};
static void start_install(Launcher *a);

#ifdef _WIN32
static int spawn_update(Launcher *a, int install) {
    Updates *u=&a->updates;
    SECURITY_ATTRIBUTES sa={sizeof(sa),NULL,TRUE};
    HANDLE read_end=NULL,write_end=NULL;
    STARTUPINFOW si={0};
    PROCESS_INFORMATION pi={0};
    si.cb=sizeof(si);
    wchar_t *cwd=wide(a->base);
    char *path=join(a->base,"runtime/prince-update.exe");
    char *temp=join(a->base,"runtime/prince-update-running.exe");
    wchar_t *exe=path?wide(path):NULL, *copy=temp?wide(temp):NULL;
    free(path);free(temp);
    char cmd[96];
    SDL_snprintf(cmd,sizeof(cmd),"prince-update %s %s",install?"install":"check",install?u->version:REMASTERED_VERSION);
    wchar_t *line=wide(cmd);
    int ok=0;
    if(!exe || !copy || !cwd || !line) goto done;
    if(install) {
        DeleteFileW(copy);
        if(!CopyFileW(exe,copy,TRUE)) goto done;
    }
    if(!CreatePipe(&read_end,&u->input,&sa,0) || !CreatePipe(&u->output,&write_end,&sa,0) ||
       !SetHandleInformation(u->input,HANDLE_FLAG_INHERIT,0) ||
       !SetHandleInformation(u->output,HANDLE_FLAG_INHERIT,0)) goto done;
    si.dwFlags=STARTF_USESTDHANDLES;
    si.hStdInput=read_end;si.hStdOutput=write_end;si.hStdError=write_end;
    if(!CreateProcessW(install?copy:exe,line,NULL,NULL,TRUE,CREATE_NO_WINDOW,NULL,cwd,&si,&pi)) goto done;
    CloseHandle(pi.hThread);
    u->process=pi.hProcess;ok=1;
done:
    free(cwd);free(exe);free(copy);free(line);
    if(read_end)CloseHandle(read_end);
    if(write_end)CloseHandle(write_end);
    if(!ok) {
        if(u->output) CloseHandle(u->output);
        if(u->input) CloseHandle(u->input);
        u->input=u->output=NULL;
    }
    return ok;
}
static int update_read(Updates *u,char *buf,int n) {
    DWORD bytes=0,got=0;
    if(!PeekNamedPipe(u->output,NULL,0,NULL,&bytes,NULL) || !bytes) return 0;
    return ReadFile(u->output,buf,SDL_min(bytes,(DWORD)n),&got,NULL)?(int)got:0;
}
static void update_cancel(Updates *u) {
    if(u->input){CloseHandle(u->input);u->input=NULL;}
}
static int update_exit(Updates *u,int wait) {
    if(!wait && WaitForSingleObject(u->process,0)==WAIT_TIMEOUT) return -1;
    DWORD status=1;
    GetExitCodeProcess(u->process,&status);
    CloseHandle(u->process);CloseHandle(u->output);update_cancel(u);
    u->process=NULL;
    return status==0;
}
#else
static int spawn_update(Launcher *a,int install) {
    Updates *u=&a->updates;
    int in[2],out[2];
    if(pipe(in))return 0;
    if(pipe(out)){close(in[0]);close(in[1]);return 0;}
    char *path=join(a->base,"runtime/prince-update");
    char *args[]={path,install?"install":"check",install?u->version:REMASTERED_VERSION,NULL};
    posix_spawn_file_actions_t actions;
    int ok=0;
    if(path && !posix_spawn_file_actions_init(&actions)) {
#ifdef __APPLE__
        char **env=*_NSGetEnviron();
#else
        char **env=environ;
#endif
        ok=!fcntl(out[0],F_SETFL,O_NONBLOCK) && !fcntl(in[1],F_SETFD,FD_CLOEXEC) &&
           !fcntl(out[0],F_SETFD,FD_CLOEXEC) &&
           !posix_spawn_file_actions_adddup2(&actions,in[0],STDIN_FILENO) &&
           !posix_spawn_file_actions_adddup2(&actions,out[1],STDOUT_FILENO) &&
           !posix_spawn_file_actions_addclose(&actions,in[0]) &&
           !posix_spawn_file_actions_addclose(&actions,out[1]) &&
           !posix_spawn(&u->process,path,&actions,NULL,args,env);
        posix_spawn_file_actions_destroy(&actions);
    }
    close(in[0]);close(out[1]);free(path);
    if(!ok){close(in[1]);close(out[0]);u->process=0;return 0;}
    u->input=in[1];u->output=out[0];
    return 1;
}
static int update_read(Updates *u,char *buf,int n) {return (int)read(u->output,buf,n);}
static void update_cancel(Updates *u) {
    if(u->input>=0){close(u->input);u->input=-1;}
}
static int update_exit(Updates *u,int wait) {
    int status=0;
    pid_t pid=waitpid(u->process,&status,wait?0:WNOHANG);
    if(!pid || (pid<0 && errno==EINTR))return -1;
    u->process=0;
    close(u->output);update_cancel(u);
    return pid>0 && WIFEXITED(status) && WEXITSTATUS(status)==0;
}
#endif

static void begin_update(Launcher *a,int install) {
    Updates *u=&a->updates;
    if(u->process || a->transfer)return;
    if(!install) {
        SDL_zero(u->packs);
        u->checked=u->game_ok=u->packs_ok=u->row=0;
        u->version[0]=0;
        char *path=join(a->base,"runtime/version.txt");
        u->packaged=path && readable(path);
        free(path);
    }
    a->confirm=0;
    a->notice[0]=0;
    u->progress=u->used=u->applying=u->cancelled=0;
    u->busy=install;
    if(!spawn_update(a,install)){
        u->busy=0;
        if(a->page==UPDATE_PAGE)SDL_strlcpy(a->notice,"Updater unavailable. Check the installation.",sizeof(a->notice));
    }
}

static int pending(Launcher *a,int *list) {
    Updates *u=&a->updates;
    int count=0;
    if(u->version[0])list[count++]=-1;
    for(int i=0;i<PACK_COUNT;i++)
        if(a->installed[i]==1 && u->packs[i].previous[0])list[count++]=i;
    return count;
}

static void update_source(Launcher *a,int i,int replace) {
    PackRevision *r=&a->updates.packs[i];
    PackInstall *j=&a->install;
    if(!r->info.id || (!replace && (j->local || !j->download || !j->download->path)))return;
    j->download=&r->info;
    j->previous_sha=replace?r->previous:NULL;
    if(replace){SDL_free(j->local);j->local=NULL;}
    SDL_snprintf(j->url,sizeof(j->url),"https://prince-remastered-packs.pages.dev/%s",r->path);
}

static void update_record(Launcher *a) {
    Updates *u=&a->updates;
    char id[32],old[65],patch[65],output[65],g[8],p[8];
    int size,result;
    if(u->busy) {
        if(sscanf(u->line,"progress %d",&result)==1)u->progress=SDL_clamp(result,0,99);
        if(!strcmp(u->line,"ready") && !u->cancelled && a->running) {
#ifdef _WIN32
            DWORD n;
            if(WriteFile(u->input,"Y",1,&n,NULL) && n==1){u->applying=1;a->running=0;}
#else
            void (*prev)(int)=signal(SIGPIPE,SIG_IGN);
            u->applying=write(u->input,"Y",1)==1;
            signal(SIGPIPE,prev);
#endif
            update_cancel(u);
        }
    } else if(sscanf(u->line,"game %23[0-9.] %d",id,&size)==2) {
        SDL_strlcpy(u->version,id,sizeof(u->version));
        u->game_size=size;
    } else if(sscanf(u->line,"checked %7s %7s",g,p)==2){
        u->game_ok=!strcmp(g,"true");u->packs_ok=!strcmp(p,"true");u->checked=1;
    } else if(sscanf(u->line,"pack %31s %d %d %64[0-9a-f] %64[0-9a-f] %64s",id,&size,&result,patch,output,old)==6 &&
              size>=16 && size<=67108864 && result>=16 && result<=67108864 &&
              strlen(patch)==64 && strlen(output)==64 && (strlen(old)==64 || !strcmp(old,"-"))) {
        for(int i=0;i<PACK_COUNT;i++)if(!strcmp(id,candidate_paks[i].id)){
            const PackDownload *entry=pack_catalog_entry(id);
            if(!entry)break;
            PackRevision *r=&u->packs[i];
            SDL_strlcpy(r->sha,patch,sizeof(r->sha));
            SDL_strlcpy(r->output,output,sizeof(r->output));
            if(strlen(old)==64)SDL_strlcpy(r->previous,old,sizeof(r->previous));
            SDL_snprintf(r->path,sizeof(r->path),"%.12s/%s",patch,entry->filename);
            r->info=(PackDownload){entry->id,entry->filename,r->path,(size_t)size,(size_t)result,r->sha,r->output};
            if(i==a->selected && !a->transfer)update_source(a,i,0);
        }
    }
}

static void poll_updates(Launcher *a) {
    Updates *u=&a->updates;
    if(!u->process)return;
    int n;
    char buf[1024];
    while((n=update_read(u,buf,sizeof(buf)))>0)for(int i=0;i<n;i++){
        if(buf[i]=='\n'){
            u->line[u->used]=0;update_record(a);u->used=0;
        } else if(u->used<(int)sizeof(u->line)-1)u->line[u->used++]=buf[i];
    }
    // Do not discard the last pipe record if the process exits between
    // reading the pipe and polling its status.
    if(!u->busy && !u->checked) {
#ifdef _WIN32
        DWORD avail=0;
        if(PeekNamedPipe(u->output,NULL,0,NULL,&avail,NULL))return;
#else
        if(n<0 && (errno==EAGAIN || errno==EINTR))return;
#endif
    }
    int ok=update_exit(u,0);
    if(ok<0)return;
    if(u->busy){
        if(ok && u->applying){u->restart=1;a->running=0;}
        else SDL_strlcpy(a->notice,u->cancelled?"Update cancelled.":"Update failed. Check connection, space and permissions.",sizeof(a->notice));
        u->busy=u->applying=0;
    }
}

static SDL_Rect update_box(int row){return (SDL_Rect){34,202+66*row,892,58};}

static void draw_updates(Launcher *a) {
    Updates *u=&a->updates;
    SDL_Renderer *r=a->renderer;
    int list[PACK_COUNT+1],count=pending(a,list);
    char buf[128];
    label(a,36,127,TITLE_FONT,cream,"Updates");
    label(a,36,165,BODY,soft,"Installed game   /   v" REMASTERED_VERSION);
    int busy=u->busy || a->transfer;
    if(!busy && count){
        border(r,check_box,u->row==count?amber:rule);
        centered(a,check_box,BOLD,u->process?soft:amber,u->process?"Checking...":"Check again");
    }
    for(int k=0;k<count;k++){
        int i=list[k];
        SDL_Rect b=update_box(k);
        fill(r,b,k==u->row?(SDL_Color){41,39,50,255}:panel);
        border(r,b,k==u->row?amber:rule);
        if(i<0)SDL_snprintf(buf,sizeof(buf),"Game   /   v%s",u->version);
        else SDL_snprintf(buf,sizeof(buf),"%s",candidate_paks[i].name);
        label(a,55,b.y+29,BOLD,k==u->row?amber:cream,buf);
        SDL_snprintf(buf,sizeof(buf),"%.2f MiB",(i<0?(size_t)u->game_size:u->packs[i].info.size)/1048576.0);
        label(a,564,b.y+29,SMALL,soft,buf);
        label(a,726,b.y+29,BOLD,mint,i<0?"Game update":"Pack update");
    }
    if(!count){
        SDL_Rect summary={34,223,892,184};
        fill(r,summary,panel);border(r,summary,rule);
        centered(a,(SDL_Rect){34,244,892,56},BOLD,cream,u->process?"Looking for updates...":
            u->game_ok && u->packs_ok?"Game and installed packs are up to date.":
            u->game_ok?"Game is up to date.":"No available updates found.");
        int installed=0;
        for(int i=0;i<PACK_COUNT;i++)if(i!=DOS && a->installed[i]==1)installed++;
        SDL_snprintf(buf,sizeof(buf),"Optional packs installed    %d  /  %d",installed,PACK_COUNT-1);
        centered(a,(SDL_Rect){34,294,892,36},BODY,soft,buf);
        centered(a,(SDL_Rect){34,337,892,36},SMALL,soft,"DOS Classic is included in game updates.");
    }
    if(!u->process && !busy && (!u->game_ok || !u->packs_ok))
        label(a,36,611,SMALL,amber,!u->game_ok && !u->packs_ok?"Could not check online. You can still play offline.":
              !u->game_ok?"Could not check game releases. Try again later.":"Online pack list unavailable. Using the built-in list.");
    line(r,34,625,926,625,rule);
    int game=u->row<count && list[u->row]<0;
    int pct=u->busy?u->progress:SDL_AtomicGet(&a->install.percent);
    int disabled=busy?(u->applying || u->cancelled || pct>=97):(u->process!=0 || (game && !u->packaged));
    if(busy){
        SDL_snprintf(buf,sizeof(buf),"%s    %d%%",u->applying?"Restarting":u->cancelled?"Cancelling":pct>=(u->busy?92:97)?"Verifying":"Downloading",pct);
        label(a,36,651,BODY,ink,buf);
        fill(r,(SDL_Rect){36,678,550,5},rule);fill(r,(SDL_Rect){36,678,pct*550/100,5},amber);
    } else {
        const char *hint=a->notice[0]?a->notice:game && !u->packaged?"Source checkout. Install a release to update the game.":
            a->confirm?(game?"Install and restart? Your saves and settings stay in place.":"Replace this pack with the latest artwork?"):
            "Only published packs are updated. Custom artwork stays in place.";
        label(a,36,664,SMALL,a->notice[0]?amber:soft,hint);
    }
    const char *action=busy?(disabled?"Finishing...":"Cancel"):u->process?"Checking...":u->row==count?"Check again":
        a->confirm?(game?"Install & restart":"Install now"):game?"Update game":"Update pack";
    fill(r,primary,disabled?rule:amber);
    centered(a,primary,BOLD,disabled?soft:navy,action);
    line(r,0,706,MW,706,rule);
    label(a,36,733,SMALL,soft,a->pad?"Up / Down   Choose      Select   Confirm      Back   Cancel      Shoulders   Tabs":
        "Up / Down   Choose      Enter   Confirm      Esc   Back      R   Check again");
}

static void update_action(Launcher *a,int x,int y,SDL_Keycode key) {
    Updates *u=&a->updates;
    int list[PACK_COUNT+1],count=pending(a,list);
    u->row=SDL_min(u->row,count);
    int enter=key==SDLK_RETURN || key==SDLK_KP_ENTER || inside(x,y,primary);
    if(u->busy || a->transfer){
        if((key==SDLK_ESCAPE || enter) && !u->applying) {
            if(u->busy){u->cancelled=1;update_cancel(u);}
            else if(SDL_AtomicGet(&a->install.percent)<97)SDL_AtomicSet(&a->install.cancel,1);
        }
        return;
    }
    if(key==SDLK_ESCAPE || key==SDLK_TAB) {
        if(a->confirm)a->confirm=0;
        else page(a,PLAY_PAGE);
        return;
    }
    if(u->process)return;
    if(key==SDLK_r || (count && inside(x,y,check_box)) || (enter && u->row==count)) {
        pack_source(&a->install,a->base,candidate_paks[a->selected].id);
        begin_update(a,0);
    } else if(enter) {
        int i=list[u->row];
        if(i<0 && !u->packaged)return;
        a->notice[0]=0;
        if(!a->confirm){a->confirm=1;return;}
        a->confirm=0;
        if(i<0)begin_update(a,1);
        else {select_pack(a,i);update_source(a,i,1);start_install(a);}
    } else {
        if(key==SDLK_UP || key==SDLK_DOWN)
            u->row=(u->row+(key==SDLK_UP?count:1))%(count+1);
        for(int k=0;k<count;k++)if(inside(x,y,update_box(k)))u->row=k;
        a->notice[0]=0;a->confirm=0;
    }
}
