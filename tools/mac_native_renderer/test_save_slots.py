"""Run after make. All saved games and settings stay in a disposable directory."""
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
src = root / 'src'
out = root / '.build/slots'
out.mkdir(parents=True, exist_ok=True)
line = next(x for x in (src/'Makefile').read_text().splitlines() if x.startswith('OBJ ='))
objects = [src/name for name in line.split('=', 1)[1].split()]
flags = shlex.split(subprocess.check_output(['pkg-config', '--cflags', '--libs', 'sdl2', 'SDL2_image'], text=True))


def run(level):
    with tempfile.TemporaryDirectory() as tmp:
        run_in(tmp, level)


def run_in(tmp, level):
    work = Path(tmp)
    shutil.copytree(root/'data', work/'data')
    shutil.copy2(root/'SDLPoP.ini', work)
    (work/'doc/images').mkdir(parents=True)
    shutil.copy2(root/'doc/images/launcher-type.png', work/'doc/images')
    binary = work/'test'
    subprocess.run(['/usr/bin/gcc', '-D_GNU_SOURCE=1', '-std=c99', '-Wall', '-I', src,
                    Path(__file__).with_suffix('.c'), *objects, '-Wl,--wrap=check_quick_op',
                    '-Wl,--wrap=process_key', '-Wl,--wrap=SDL_RenderPresent',
                    '-Wl,--wrap=SDL_GetMouseState', '-o', binary, *flags, '-lm'], check=True)
    env = dict(os.environ, HOME=tmp, SDLPOP_SAVE_PATH=tmp, SDL_VIDEODRIVER='dummy',
               SDL_AUDIODRIVER='dummy', SDL_RENDER_DRIVER='software', SLOT_CAPTURE=str(out/'menu.png'),
               HOLD_CAPTURE=str(out/'hold.png'))
    env['SAVE_TEST_LEVEL'] = level
    subprocess.run([binary, 'megahit', level, 'mute'], cwd=work, env=env, check=True, timeout=60)
    # Launch through the actual Play tab. Slot 6 was newest but is truncated.
    (work/'runtime').mkdir()
    binary.rename(work/'runtime/prince-engine')
    (work/'data/pack-manager.cfg').write_text('mac_native_full 0\n')
    harness = work/'press_continue.c'
    harness.write_text('''
#include <SDL.h>
int __real_SDL_PollEvent(SDL_Event*);
int __wrap_SDL_PollEvent(SDL_Event* e) {
    static int sent;
    if (!sent++) {
        SDL_zero(*e);
        e->type = SDL_KEYDOWN;
        e->key.keysym.sym = SDLK_c;
        return 1;
    }
    return __real_SDL_PollEvent(e);
}
''')
    launcher = work/'prince'
    subprocess.run(['/usr/bin/gcc', harness, src/'launcher.o', src/'pack_install.o',
                    src/'mac_asset_import.o', src/'mac_archive.o', '-Wl,--wrap=SDL_PollEvent',
                    '-o', launcher, *flags, '-lcrypto', '-lm'], check=True)
    subprocess.run([launcher], cwd=work, env=env, check=True, timeout=60)


for level in ('1', '4'):
    run(level)
