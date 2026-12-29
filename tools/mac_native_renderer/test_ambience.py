"""Run after make. All saved games and settings stay in a disposable directory."""
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
src = root / 'src'
out = root / '.build/ambience'
out.mkdir(parents=True, exist_ok=True)
line = next(x for x in (src/'Makefile').read_text().splitlines() if x.startswith('OBJ ='))
objects = [src/name for name in line.split('=', 1)[1].split()]
flags = shlex.split(subprocess.check_output(['pkg-config', '--cflags', '--libs', 'sdl2', 'SDL2_image'], text=True))

with tempfile.TemporaryDirectory() as tmp:
    work = Path(tmp)
    shutil.copytree(root/'data', work/'data')
    binary = work/'test'
    subprocess.run(['/usr/bin/gcc', '-D_GNU_SOURCE=1','-std=c99','-Wall','-I',src,
                    Path(__file__).with_suffix('.c'), *objects, '-Wl,--wrap=check_quick_op',
                    '-Wl,--wrap=SDL_PauseAudio','-o',binary,*flags,'-lm'],check=True)
    shutil.copy2(root/'SDLPoP.ini', work/'SDLPoP.ini')
    env = dict(os.environ, HOME=tmp, SDLPOP_SAVE_PATH=tmp, SDL_VIDEODRIVER='dummy',
               SDL_AUDIODRIVER='dummy', SDL_RENDER_DRIVER='software', AMB_OUTPUT=str(out/'preview.raw'))
    subprocess.run([binary,'megahit','1','mute','seed=621'], cwd=work, env=env, check=True, timeout=30)
