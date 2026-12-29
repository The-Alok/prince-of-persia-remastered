"""Run after make. All saved games and settings stay in a disposable directory."""
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
src = root / 'src'
out = root / '.build/torchlight'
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
                    '-o',binary,*flags,'-lm'],check=True)
    config = (root/'SDLPoP.ini').read_text()
    footage = os.environ.get("PARTICLE_FRAMES")
    for pack in ('mac_native_full','dos','sands_time','mac_prince','snes','snes_alt'):
        if footage and pack!='mac_native_full':
            continue
        if not (work/'data'/f'res_{pack}.pak').exists():
            print('Skipping missing pack',pack)
            continue
        (work/'SDLPoP.ini').write_text(config.replace('graphics_pack = mac_native_full','graphics_pack = '+pack))
        for level in ('1','4'):
            if footage and level!='1':
                continue
            folder = work/f'{pack}-{level}'
            folder.mkdir()
            env = dict(os.environ, HOME=tmp,SDLPOP_SAVE_PATH=str(folder),SDL_VIDEODRIVER='dummy',
                       SDL_AUDIODRIVER='dummy', SDL_RENDER_DRIVER='software', LIGHT_OUTPUT=str(out),
                       LIGHT_PACK=pack)
            subprocess.run([binary,'megahit',level,'mute','seed=621'],cwd=work,env=env,check=True,timeout=30)
