// SPDX-License-Identifier: GPL-3.0-or-later
// Translate controller input into the same commands as keyboard and mouse.
static int launch_pad_event(Launcher *a, SDL_Event *e) {
    if(e->type==SDL_CONTROLLERDEVICEADDED) {
        SDL_GameController *p=pad_open(e->cdevice.which);
        if(!a->pad) a->pad=p;
        return 1;
    }
    if(e->type==SDL_CONTROLLERDEVICEREMOVED) {
        SDL_GameController *p=SDL_GameControllerFromInstanceID(e->cdevice.which);
        if(p==a->pad) {a->pad=NULL;a->axis[0]=a->axis[1]=0;}
        if(p) SDL_GameControllerClose(p);
        return 1;
    }
    int b;
    if(e->type==SDL_CONTROLLERAXISMOTION) {
        int axis=e->caxis.axis;
        if(axis>1) return 1;
        int v=e->caxis.value;
        if(abs(v)<10000) {a->axis[axis]=0;return 1;}
        int d=v>0?1:-1;
        if(abs(v)<18000 || d==a->axis[axis]) return 1;
        a->axis[axis]=d;
        b=axis ? (d>0?SDL_CONTROLLER_BUTTON_DPAD_DOWN:SDL_CONTROLLER_BUTTON_DPAD_UP)
               : (d>0?SDL_CONTROLLER_BUTTON_DPAD_RIGHT:SDL_CONTROLLER_BUTTON_DPAD_LEFT);
        a->pad=SDL_GameControllerFromInstanceID(e->caxis.which);
    } else if(e->type==SDL_CONTROLLERBUTTONDOWN) {
        b=e->cbutton.button;
        a->pad=SDL_GameControllerFromInstanceID(e->cbutton.which);
    } else return 0;
    if(!a->pad) return 1;
    SDL_Keycode key=0;
    switch(b) {
        case SDL_CONTROLLER_BUTTON_A: key=SDLK_RETURN;break;
        case SDL_CONTROLLER_BUTTON_B: case SDL_CONTROLLER_BUTTON_BACK: key=SDLK_ESCAPE;break;
        case SDL_CONTROLLER_BUTTON_DPAD_UP: key=SDLK_UP;break;
        case SDL_CONTROLLER_BUTTON_DPAD_DOWN: key=SDLK_DOWN;break;
        case SDL_CONTROLLER_BUTTON_DPAD_LEFT: key=SDLK_LEFT;break;
        case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: key=SDLK_RIGHT;break;
        case SDL_CONTROLLER_BUTTON_LEFTSHOULDER:
            if(a->page && !a->transfer && !a->updates.busy){
                page(a,a->page==PLAY_PAGE?UPDATE_PAGE:a->page==UPDATE_PAGE?PACK_PAGE:PLAY_PAGE);
                return 1;
            }
            key=SDLK_TAB;break;
        case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: key=SDLK_TAB;break;
        case SDL_CONTROLLER_BUTTON_X: key=a->page==PLAY_PAGE?SDLK_c:SDLK_DELETE;break;
        case SDL_CONTROLLER_BUTTON_Y:
            if(a->page && a->page!=UPDATE_PAGE && !a->transfer) manager_click(a,skip_box.x,skip_box.y);
            return 1;
        case SDL_CONTROLLER_BUTTON_START:
            if(a->page==PACK_PAGE && !a->ready && !a->transfer) page(a,0);
            return 1;
        default: return 1;
    }
    SDL_zero(*e);
    if(a->page) {
        e->type=SDL_KEYDOWN;e->key.keysym.sym=key;
        return 0;
    }
    if(a->worker) return 1;
    int x=0,y=0;
    if(a->browse) {
        if(key==SDLK_ESCAPE) {x=660;y=160;}
        if(key==SDLK_LEFT) {x=50;y=160;}
        if(key==SDLK_RIGHT) {x=150;y=160;}
        if(a->count && (key==SDLK_UP || key==SDLK_DOWN)) {
            a->file_row=(a->file_row+a->count+(key==SDLK_UP?-1:1))%a->count;
            a->scroll=SDL_min(a->file_row,SDL_max(a->scroll,a->file_row-6));
        }
        if(a->count && key==SDLK_RETURN) {x=50;y=235+33*(a->file_row-a->scroll);}
    } else {
        if(key==SDLK_ESCAPE || key==SDLK_TAB) {page(a,PACK_PAGE);return 1;}
        if(key==SDLK_RETURN) {x=60;y=330;}
        if(key==SDLK_DELETE) {x=60;y=492;}
        if(key==SDLK_RIGHT && a->ready) {x=600;y=500;}
    }
    if(!x) return 1;
    e->type=SDL_MOUSEBUTTONUP;
    e->button.button=SDL_BUTTON_LEFT;e->button.x=x;e->button.y=y;
    return 0;
}
