#!/usr/bin/env python3
"""Exercise the real SDL launcher with controlled input, no game assets in tests.

Optional --disk exercises extraction from a privately supplied Macintosh image.
Captures are actual launcher framebuffer PNGs, not mockups. Requires Linux,
a C compiler, pkg-config, SDL2, SDL2_image and OpenSSL development libraries.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
HARNESS = r'''
#include <SDL.h>
#include <SDL_image.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int launcher_entry(int,char**);
int __real_SDL_PollEvent(SDL_Event*);
void __real_SDL_RenderPresent(SDL_Renderer*);
SDL_Window* __real_SDL_CreateWindow(const char*,int,int,int,int,Uint32);
static int frames,stage,offset,ready,saved,quit_sent;
SDL_Window* __wrap_SDL_CreateWindow(const char*t,int x,int y,int w,int h,Uint32 flags){const char*folder=getenv("UI_CAPTURE_DIR");if(folder){char marker[4096];SDL_snprintf(marker,sizeof(marker),"%s/window-opened.txt",folder);FILE*f=fopen(marker,"w");if(f){fputs("1",f);fclose(f);}}const char*m=getenv("UI_TEST_MODE");if(m&&!strcmp(m,"other-small")){w/=2;h/=2;}return __real_SDL_CreateWindow(t,x,y,w,h,flags);}
static void capture(SDL_Surface *s,const char *name) {
 const char *folder=getenv("UI_CAPTURE_DIR");if(!folder)return;
 char path[4096];SDL_snprintf(path,sizeof(path),"%s/%s.png",folder,name);IMG_SavePNG(s,path);
}
void __wrap_SDL_RenderPresent(SDL_Renderer*r) {
 int w,h;SDL_GetRendererOutputSize(r,&w,&h);
 SDL_Surface*s=SDL_CreateRGBSurfaceWithFormat(0,w,h,32,SDL_PIXELFORMAT_RGBA32);
 if(s&&SDL_RenderReadPixels(r,NULL,s->format->format,s->pixels,s->pitch)==0){
  int lw,lh;SDL_RenderGetLogicalSize(r,&lw,&lh);
  ready=lw==960 && lh==760;
  if(ready && frames==5)capture(s,"scene");
  if(ready && frames==14)capture(s,"after");
  if(ready && frames==23)capture(s,"activated");
  if(frames==1)capture(s,"initial");
  if(stage==1&&frames==3&&getenv("UI_TEST_MODE")&&!strcmp(getenv("UI_TEST_MODE"),"browse"))capture(s,"browse");
  if(ready&&!saved){capture(s,"ready");saved=1;}
  if(frames==9&&!ready)capture(s,"error-or-missing");
 }
 if(s)SDL_FreeSurface(s);
 __real_SDL_RenderPresent(r);frames++;
}
static int click(SDL_Event*e,int x,int y){memset(e,0,sizeof(*e));e->type=SDL_MOUSEBUTTONUP;e->button.button=SDL_BUTTON_LEFT;e->button.x=x;e->button.y=y;return 1;}
static int key(SDL_Event*e,SDL_Keycode k,int mod){memset(e,0,sizeof(*e));e->type=SDL_KEYDOWN;e->key.keysym.sym=k;e->key.keysym.mod=mod;return 1;}
int __wrap_SDL_PollEvent(SDL_Event*e) {
 const char *mode=getenv("UI_TEST_MODE"),*path=getenv("UI_TEST_DISK");
 if(mode && !strcmp(mode,"update-game")) {
  char marker[4096];SDL_snprintf(marker,sizeof(marker),"%s/applied",getenv("UI_CAPTURE_DIR"));
  FILE* f=fopen(marker,"rb");
  if(f){fclose(f);if(frames==5 && !quit_sent){quit_sent=1;memset(e,0,sizeof(*e));e->type=SDL_QUIT;return 1;}}
  else {
   if(frames>=6 && stage==0){stage++;return click(e,500,40);}
   if(frames>=9 && stage==1){stage++;return key(e,SDLK_RETURN,0);}
   if(frames>=14 && stage==2){stage++;return key(e,SDLK_RETURN,0);}
  }
  return __real_SDL_PollEvent(e);
 }
 if(mode && !strcmp(mode,"updates")) {
  if(frames>=6 && stage==0){stage++;return key(e,SDLK_u,0);}
  if(frames>=9 && stage==1){stage++;return key(e,SDLK_DOWN,0);}
  if(frames>=12 && stage==2){stage++;return key(e,SDLK_RETURN,0);}
  if(frames>=17 && stage==3){stage++;return click(e,810,660);}
  if(frames>=40 && !quit_sent){quit_sent=1;memset(e,0,sizeof(*e));e->type=SDL_QUIT;return 1;}
  return __real_SDL_PollEvent(e);
 }
 if(mode && !strcmp(mode,"pad")) {
  static SDL_Joystick *pad;
  static const int buttons[]={SDL_CONTROLLER_BUTTON_RIGHTSHOULDER,SDL_CONTROLLER_BUTTON_DPAD_DOWN,
   SDL_CONTROLLER_BUTTON_B,SDL_CONTROLLER_BUTTON_Y,SDL_CONTROLLER_BUTTON_A};
  if(frames==1 && !pad) {
   int i=SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER,SDL_CONTROLLER_AXIS_MAX,SDL_CONTROLLER_BUTTON_MAX,0);
   pad=SDL_JoystickOpen(i);
   if(!pad) abort();
  }
  if(pad && stage<10 && frames>=3+stage*2) {
   if(SDL_JoystickSetVirtualButton(pad,buttons[stage/2],!(stage%2))) abort();
   stage++;
  }
  return __real_SDL_PollEvent(e);
 }
 if(mode && !strncmp(mode,"pack-",5)) {
  if(!strncmp(mode,"pack-fetch-",11)) {
   static int appeared;
   const char *target=getenv("UI_EXPECT_PACK");
   if(frames>=2 && stage==0){stage++;return click(e,840,40);}
   if(frames>=5 && stage==1){stage++;return click(e,110,165+66*atoi(getenv("UI_PACK_ROW")));}
   if(frames>=9 && stage==2){stage++;return click(e,806,660);}
   if(stage==3 && !appeared){FILE *f=fopen(target,"rb");if(f){fclose(f);appeared=frames;}}
   if(appeared && frames>=appeared+5 && stage==3){stage++;return key(e,SDLK_RETURN,0);}
   if(appeared && frames>=appeared+9 && stage==4){stage++;return key(e,SDLK_RETURN,0);}
   return __real_SDL_PollEvent(e);
  }
  if(!strcmp(mode,"pack-browse")){
   if(frames>=2 && stage==0){stage++;return click(e,840,40);}
   if(frames>=4 && stage==1){stage++;return key(e,SDLK_LEFT,0);}
   if(frames>=8 && stage==2){stage++;return click(e,110,225);}
   if(frames>=12 && stage==3){stage++;return click(e,800,660);}
   if(frames>=15 && stage==4){stage++;return key(e,SDLK_RETURN,0);}
   return __real_SDL_PollEvent(e);
  }
  if(frames>=3 && !stage) {stage++;return click(e,490,600);}
  if(frames>=6 && stage==1){stage++;return click(e,562,600);}
  if(frames>=8 && stage==2){stage++;if(strcmp(mode,"pack-remove"))return click(e,806,660);}
  if(!strcmp(mode,"pack-install") || !strcmp(mode,"pack-restore")) {
   if(frames>=18 && stage==3){stage++;return key(e,SDLK_RETURN,0);}
   if(frames>=24 && stage==4){stage++;return click(e,50,730);}
   if(frames>=26 && stage==5){stage++;return click(e,800,660);}
  }
  if(!strcmp(mode,"pack-remove")) {
   if(frames>=12 && stage==3){stage++;return click(e,130,160);}
   if(frames>=14 && stage==4){stage++;return click(e,800,660);}
   if(frames>=16 && stage==5){stage++;return click(e,100,490);}
   if(frames>=18 && stage==6){stage++;return click(e,640,660);}
   if(frames>=20 && stage==7){stage++;return click(e,800,660);}
  }
  if(frames>28 && !quit_sent){quit_sent=1;memset(e,0,sizeof(*e));e->type=SDL_QUIT;return 1;}
  return __real_SDL_PollEvent(e);
 }
 if(mode&&!strcmp(mode,"browse")){
  if(stage==0&&frames>=2){stage=1;return click(e,100,330);}
  if(stage==1&&frames>=4){stage=2;return key(e,SDLK_a,KMOD_CTRL);}
  if(stage==2){if(path&&path[offset]){memset(e,0,sizeof(*e));e->type=SDL_TEXTINPUT;size_t n=strlen(path+offset);if(n>31)n=31;memcpy(e->text.text,path+offset,n);offset+=n;return 1;}stage=3;return key(e,SDLK_RETURN,0);}
 }
 if(mode&&(!strcmp(mode,"other")||!strcmp(mode,"other-small"))){
  if(stage==0&&frames>=2){stage=1;return click(e,650,500);} /* Disabled Play must do nothing. */
  if(stage==1&&frames>=5){stage=2;return click(e,100,500);}
 }else if(ready&&frames>=8&&stage!=20){stage=20;return click(e,710,665);}
 if(!quit_sent&&((mode&&!strcmp(mode,"error")&&frames>=12)||frames>400)){quit_sent=1;memset(e,0,sizeof(*e));e->type=SDL_QUIT;return 1;}
 return __real_SDL_PollEvent(e);
}
int main(int argc,char**argv){return launcher_entry(argc,argv);}
'''
STUB = r'''
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
int main(int argc,char**argv){char cwd[4096];FILE*f=fopen(getenv("UI_TEST_RESULT"),"w");if(!f)return 9;
fprintf(f,"cwd=%s\n",getcwd(cwd,sizeof(cwd)));for(int i=0;i<argc;i++)fprintf(f,"arg%d=%s\n",i,argv[i]);fclose(f);return 0;}
'''
IMPORT = r'''
#include "mac_asset_import.h"
#include <stdio.h>
int main(int argc,char**argv){char e[512];if(argc!=3)return 2;int ok=mac_import_disk(argv[1],argv[2],e,sizeof(e));if(!ok)fprintf(stderr,"%s\n",e);return ok?0:1;}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--disk', type=Path)
    parser.add_argument('--archive', type=Path, action='append', default=[])
    parser.add_argument('--output', type=Path, default=ROOT/'screenshots/launcher-v1.0.1')
    parser.add_argument('--addon', type=Path, help='Exercise the installed manager using a private local .ppr file and Mac pack')
    parser.add_argument('--live-packs', action='store_true', help='Test all five real Cloudflare downloads with clean DOS installations')
    parser.add_argument('--local-packs', type=Path, help='Test offline installation from a staged Pages directory')
    args = parser.parse_args()
    (ROOT/'.build').mkdir(exist_ok=True)
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=True)
    flags = shlex.split(subprocess.check_output(['pkg-config', '--cflags', '--libs', 'sdl2', 'SDL2_image'], text=True))
    with tempfile.TemporaryDirectory(prefix='launcher-tests-', dir=ROOT/'.build') as temporary:
        work = Path(temporary)
        (work/'harness.c').write_text(HARNESS)
        (work/'engine.c').write_text(STUB)
        (work/'import.c').write_text(IMPORT)
        compiler = ['/usr/bin/gcc', '-D_GNU_SOURCE=1', '-std=c99', '-O1', '-g', '-Wall', '-Wextra', '-I'+str(ROOT/'src')]
        subprocess.run([*compiler, '-Dmain=launcher_entry', '-c', str(ROOT/'src/launcher.c'), '-o', str(work/'launcher.o'), *flags], check=True)
        subprocess.run([*compiler, str(work/'harness.c'), str(work/'launcher.o'), str(ROOT/'src/pack_install.c'), '-lcrypto', str(ROOT/'src/mac_asset_import.c'), str(ROOT/'src/mac_archive.c'), '-Wl,--wrap=SDL_RenderPresent', '-Wl,--wrap=SDL_PollEvent', '-Wl,--wrap=SDL_CreateWindow', '-o', str(work/'ui'), *flags], check=True)
        subprocess.run([*compiler, str(work/'engine.c'), '-o', str(work/'engine')], check=True)
        subprocess.run([*compiler, str(work/'import.c'), str(ROOT/'src/mac_asset_import.c'), str(ROOT/'src/mac_archive.c'), '-o', str(work/'importer'), *flags], check=True)
        total = 0

        def game(name):
            folder = work/name
            (folder/'data').mkdir(parents=True)
            (folder/'runtime').mkdir()
            shutil.copytree(ROOT/'doc/images', folder/'doc/images')
            shutil.copy2(work/'ui', folder/'prince')
            shutil.copy2(work/'engine', folder/'runtime/prince-engine')
            return folder

        def run(folder, mode, disk=None, expect_game=True, pack_id=None, row=0):
            nonlocal total
            captures = output/(mode if mode.startswith('pack-') else folder.name)
            captures.mkdir(exist_ok=True)
            result = folder/'result.txt'
            window_marker = captures/'window-opened.txt'
            window_marker.unlink(missing_ok=True)
            env = dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy', SDL_RENDER_DRIVER='software',
                       UI_TEST_MODE=mode, UI_TEST_DISK=str(disk or ''), UI_CAPTURE_DIR=str(captures),
                       UI_TEST_RESULT=str(result), PATH='/no-interpreter-needed', HOME=str(work))
            if pack_id:
                env.update(UI_EXPECT_PACK=str(folder/f'data/res_{pack_id}.pak'), UI_PACK_ROW=str(row))
            result.unlink(missing_ok=True)
            cli = ['--packs'] if mode.startswith('pack-') and mode != 'pack-browse' and not pack_id else []
            subprocess.run([str(folder/'prince'), *cli], cwd=work, env=env, check=True, timeout=60 if pack_id else 20)
            assert result.exists() == expect_game
            if expect_game:
                text = result.read_text()
                assert f'cwd={folder}' in text and f'arg0={folder}/prince' in text
                expected_id = pack_id or ('dos' if mode.startswith('other') or mode in ('pack-browse','pad') else
                               'sands_time' if mode in ('pack-install','pack-restore','skip') else 'mac_native_full')
                assert f'arg1=graphics={expected_id}' in text, text
                assert window_marker.exists()
            total += 1

        updating = game('restart')
        shutil.copy2(ROOT/'data/res_dos.pak', updating/'data')
        (updating/'runtime/version.txt').write_text('1.2.0')
        marker = output/'restart/applied'
        marker.unlink(missing_ok=True)
        helper = updating/'runtime/prince-update'
        helper.write_text(r"""#!/bin/sh
if [ "$1" = install ]; then
    [ "$2" = 9.1.0 ] || exit 1
    echo progress 75
    echo ready
    token=$(/bin/cat)
    [ "$token" = Y ] || exit 1
    echo installed > "$UI_CAPTURE_DIR/applied"
elif [ -f "$UI_CAPTURE_DIR/applied" ]; then
    echo restarted >> "$UI_CAPTURE_DIR/applied"
else
    echo game 9.1.0 12345678
fi
echo checked true true
""")
        helper.chmod(0o755)
        run(updating, 'update-game', expect_game=False)
        assert marker.read_text().splitlines() == ['installed', 'restarted']

        pad = game('controller')
        shutil.copy2(ROOT/'data/res_dos.pak', pad/'data')
        (pad/'data/pack-manager.cfg').write_text('dos 0\n')
        run(pad, 'pad')
        assert (pad/'data/pack-manager.cfg').read_text() == 'dos 1\n'

        missing = game('missing-image')
        run(missing, 'other')
        assert not (missing/'data/res_mac_native_full.pak').exists()
        run(game('small-window'), 'other-small')
        bad = game('invalid-image')
        (bad/'bad.dsk').write_bytes(b'not a Macintosh disk')
        run(bad, 'error', expect_game=False)
        assert not (bad/'data/res_mac_native_full.pak').exists()
        ambiguous = game('multiple-images')
        (ambiguous/'one.dsk').write_bytes(b'one')
        (ambiguous/'two.hfs').write_bytes(b'two')
        run(ambiguous, 'error', expect_game=False)

        # Parser rejection, original/output preservation, and temporary cleanup.
        for data in (b'', b'\0'*4096, b'bad image', b'ER\x02\0'+bytes(4092)):
            source = work/'bad.dsk'; target = work/'not-created.pak'
            source.write_bytes(data)
            result = subprocess.run([str(work/'importer'), str(source), str(target)], capture_output=True)
            assert result.returncode == 1 and not target.exists() and source.read_bytes() == data
            total += 1

        if args.disk:
            from build_mac_graphics_pack import graphics_from_disk, pack_bytes
            from test_mac_disk_import import dc42, partitioned
            image = args.disk.read_bytes()
            expected = pack_bytes(graphics_from_disk(image)[0])
            source = work/'my image ü.hfs'
            source.write_bytes(image)
            source.chmod(0o444)
            for name, content in (('raw.hfs', image), ('raw.dsk', image), ('diskcopy.dsk', dc42(image)), ('partition.hfs', partitioned(image))):
                disk = work/name; target = work/(name+'.pak'); disk.write_bytes(content)
                subprocess.run([str(work/'importer'), str(disk), str(target)], check=True)
                assert target.read_bytes() == expected and disk.read_bytes() == content
                total += 1
            # Existing output is never replaced, even when extraction succeeds.
            protected = work/'keep.pak'; protected.write_bytes(b'preserve me')
            result = subprocess.run([str(work/'importer'), str(source), str(protected)], capture_output=True)
            assert result.returncode == 1 and protected.read_bytes() == b'preserve me'
            assert not list(work.glob('*.tmp'))
            total += 1
            browsed = game('browse-image')
            run(browsed, 'browse', source)
            assert (browsed/'data/res_mac_native_full.pak').read_bytes() == expected
            before = (browsed/'data/res_mac_native_full.pak').stat().st_mtime_ns
            (browsed/'result.txt').unlink()
            run(browsed, 'cached')
            assert (browsed/'data/res_mac_native_full.pak').stat().st_mtime_ns == before
            automatic = game('auto-detect-image')
            (automatic/'PoP1.dsk').write_bytes(image)
            run(automatic, 'automatic')
            assert (automatic/'data/res_mac_native_full.pak').read_bytes() == expected
            assert hashlib.sha256(args.disk.read_bytes()).digest() == hashlib.sha256(image).digest()
        for index, archive in enumerate(args.archive):
            folder = game(f'archive-{index}')
            shutil.copy2(archive, folder/archive.name)
            run(folder, 'automatic')
            pack = folder/'data/res_mac_native_full.pak'
            assert pack.exists()
            if args.disk:
                assert pack.read_bytes() == expected
            run(folder, 'cached')
        if args.live_packs or args.local_packs:
            for row, (pack_id, name) in enumerate([('sands_time','sands-time'),('mac_native_full','mac-native'),
                                                   ('mac_prince','snes-1'),('snes_alt','snes-2'),('snes','snes-3')]):
                for method in (['offline'] if args.local_packs else []) + (['cloud'] if args.live_packs else []):
                    mode = f'pack-fetch-{method}-{name}'
                    folder = game(mode)
                    dos = folder/'data/res_dos.pak'
                    shutil.copy2(ROOT/'data/res_dos.pak', dos)
                    if method == 'offline':
                        catalog = (ROOT/'src/pack_downloads.inc').read_text()
                        entry = catalog.split('{"' + pack_id + '",', 1)[1].split('}', 1)[0]
                        patch = args.local_packs / entry.split('"')[3]
                        shutil.copy2(patch, folder/patch.name)
                    run(folder, mode, pack_id=pack_id, row=row)
                    pack = folder/f'data/res_{pack_id}.pak'
                    data = pack.read_bytes()
                    reference = ROOT/'data'/pack.name
                    if reference.exists():
                        assert data == reference.read_bytes()
                    else:
                        # A new DOS-only checkout has no reference artwork.
                        catalog = (ROOT/'src/pack_downloads.inc').read_text()
                        entry = catalog.split('{"' + pack_id + '",', 1)[1].split('}', 1)[0]
                        assert entry.rstrip().endswith('"' + hashlib.sha256(data).hexdigest() + '"')
                    assert dos.read_bytes() == (ROOT/'data/res_dos.pak').read_bytes()
                    assert set((folder/'data').glob('*.pak')) == {dos, pack}
                    assert (folder/'data/pack-manager.cfg').read_text() == f'{pack_id} 0\n'
                    print(f'PASS {method} {name}', flush=True)
        if args.local_packs:
            # The v1.1.1 pack gains only the v1.1.2 standing pose in memory.
            # Newer and custom artwork and files on disk stay untouched.
            motion_game = game('motion-sands')
            shutil.copy2(ROOT/'data/res_dos.pak', motion_game/'data')
            shutil.copy2(args.local_packs/'76a22ea0fedf/sands-time.ppr', motion_game)
            run(motion_game, 'pack-fetch-motion', pack_id='sands_time')
            motion = motion_game/'data/res_sands_time.pak'
            assert hashlib.sha256(motion.read_bytes()).hexdigest() == 'f156cb39bfc74cf20b9450d4845da6a0516d913c81957cfb000b2245a15b9c9a'
            prior = game('standing-sands')
            shutil.copy2(ROOT/'data/res_dos.pak', prior/'data')
            shutil.copy2(args.local_packs/'7f5281fbb20c/sands-time.ppr', prior)
            run(prior, 'pack-fetch-standing', pack_id='sands_time')
            standing = prior/'data/res_sands_time.pak'
            assert hashlib.sha256(standing.read_bytes()).hexdigest() == '239ea6ee6b35f15d0edc3a8508db76ba9adee13dbfd735860d3a21527d9c913e'
            old = game('old-sands')
            shutil.copy2(ROOT/'data/res_dos.pak', old/'data')
            shutil.copy2(args.local_packs/'23813cbba19a/sands-time.ppr', old)
            run(old, 'pack-fetch-previous', pack_id='sands_time')
            previous = old/'data/res_sands_time.pak'
            current = work/'pack-fetch-offline-sands-time/data/res_sands_time.pak'
            original = previous.read_bytes()
            assert hashlib.sha256(original).hexdigest() == '2d05d6930c342c0f0470b5e745293bc49391a0593d67b5407dd19b29a10873e9'
            (work/'compat.c').write_text(r"""
#include "pak.c"
int main(int argc,char **argv) {
    if (argc != 2 || !load_pak_buffer(argv[1])) return 1;
    return fwrite(pak_buffer,1,pak_buffer_size,stdout) != pak_buffer_size;
}
""")
            subprocess.run([*compiler, '-ffunction-sections', '-fdata-sections', str(work/'compat.c'),
                            '-Wl,--gc-sections', '-o', work/'compat', *flags, '-lm'], check=True)
            custom = work/'custom.pak'
            custom.write_bytes(original[:-1]+bytes([original[-1]^1]))
            for path in (previous, standing, motion, current, custom):
                expected = standing if path == previous else path
                assert subprocess.check_output([work/'compat', path]) == expected.read_bytes()
            assert previous.read_bytes() == original
            print('PASS previous, current and custom Sands packs', flush=True)
            # Simulated private helper pipe, real SDL input, installer, checksums and file I/O.
            entry = json.loads((ROOT/'tools/updater/packs.json').read_text())['sands_time']
            source = args.local_packs/entry['patch'][:12]/'sands-time.ppr'
            for case in ('success', 'changed', 'damaged'):
                target = game('updates-'+case)
                shutil.copy2(ROOT/'data/res_dos.pak', target/'data')
                dest = target/'data/res_sands_time.pak'
                shutil.copy2(custom if case=='changed' else previous, dest)
                before = dest.read_bytes()
                stale = target/'sands-time.ppr'
                stale.write_bytes(b'stale add-on')
                backup = dest.with_suffix('.pak.disabled')
                backup.write_bytes(b'preserved')
                prefs = target/'data/pack-manager.cfg'
                prefs.write_text('sands_time 0\n')
                blob = source.read_bytes()
                (target/'payload').write_bytes(blob[:-1]+b'!' if case=='damaged' else blob)
                helper = target/'runtime/prince-update'
                helper.write_text(f"""#!/bin/sh
if [ "$1" = fetch ]; then
    exec /bin/cat "${{0%/*}}/../payload"
fi
echo game 9.1.0 12345678
echo pack sands_time {entry['size']} {entry['outputSize']} {entry['patch']} {entry['output']} {hashlib.sha256(original).hexdigest()}
echo checked true true
""")
                helper.chmod(0o755)
                (target/'runtime/version.txt').write_text('1.2.0')
                run(target, 'updates', expect_game=False)
                assert dest.read_bytes() == (current.read_bytes() if case=='success' else before)
                assert backup.read_bytes()==b'preserved' and stale.read_bytes()==b'stale add-on'
                assert prefs.read_text()=='sands_time 0\n'
                assert not list((target/'data').glob('*.tmp'))
                print('PASS launcher update', case, flush=True)
        if args.addon:
            folder = game('manager')
            for f in (ROOT/'data').glob('res_*.pak'):
                if f.name != 'res_sands_time.pak':
                    shutil.copy2(f, folder/'data'/f.name)
            sands = folder/'data/res_sands_time.pak'
            disabled = sands.with_suffix('.pak.disabled')
            full = (ROOT/'data/res_sands_time.pak').read_bytes()
            base = folder/'data/res_mac_native_full.pak'
            original = base.read_bytes()
            patch = folder/'sands-time.ppr'
            # Keep the offline test independent of public download availability.
            source = folder/'data/sands-source.cfg'
            source.write_text('')
            run(folder, 'pack-missing', expect_game=False)
            source.unlink()
            assert not sands.exists()
            content = args.addon.read_bytes()
            patch.write_bytes(content[:-1]+bytes([content[-1]^1]))
            run(folder, 'pack-invalid', expect_game=False)
            assert not sands.exists()
            patch.write_bytes(content)
            run(folder, 'pack-install')
            assert sands.read_bytes() == full and base.read_bytes() == original
            assert (folder/'data/pack-manager.cfg').read_text() == 'sands_time 1\n'
            run(folder, 'skip')
            run(folder, 'pack-remove', expect_game=False)
            assert not sands.exists() and disabled.read_bytes() == full
            run(folder, 'pack-restore')
            assert sands.read_bytes() == full and not disabled.exists()
            (folder/'data/pack-manager.cfg').write_text('mac_native_full 0\n')
            run(folder,'pack-browse')
            assert (folder/'data/pack-manager.cfg').read_text() == 'dos 0\n'
            assert base.read_bytes() == original and not list((folder/'data').glob('*.tmp'))
        print(f'PASS: {total} launcher/import scenarios; actual UI captures: {output}')


if __name__ == '__main__':
    main()
