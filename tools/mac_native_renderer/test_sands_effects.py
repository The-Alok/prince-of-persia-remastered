"""Render Sands effects with real gameplay objects and check isolation across graphics packs."""
from pathlib import Path
import os
import shlex
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
src = root / 'src'
out = root / '.build/sands-fx/frames'
out.mkdir(parents=True, exist_ok=True)
line = next(s for s in (src/'Makefile').read_text().splitlines() if s.startswith('OBJ ='))
objects = [src/name for name in line.split('=', 1)[1].split()]
flags = shlex.split(subprocess.check_output(['pkg-config', '--cflags', '--libs', 'sdl2', 'SDL2_image'], text=True))

with tempfile.TemporaryDirectory() as tmp:
    work = Path(tmp)
    binary = work/'test'
    subprocess.run(['gcc', '-D_GNU_SOURCE=1', '-std=c99', '-Wall', '-I', src,
                    Path(__file__).with_suffix('.c'), *objects, '-Wl,--wrap=check_quick_op',
                    '-o', binary, *flags, '-lm'], check=True)
    for pack in ('sands_time', 'mac_native_full', 'dos', 'mac_prince', 'snes_alt', 'snes'):
        folder = work/pack
        folder.mkdir()
        env = dict(os.environ, HOME=str(folder), SDLPOP_SAVE_PATH=str(folder), SDL_VIDEODRIVER='dummy',
                   SDL_AUDIODRIVER='dummy', SDL_RENDER_DRIVER='software', FX_OUTPUT=str(out))
        subprocess.run([binary, 'megahit', '1', 'mute', 'seed=621', 'graphics='+pack],
                       cwd=root, env=env, check=True, timeout=90)
