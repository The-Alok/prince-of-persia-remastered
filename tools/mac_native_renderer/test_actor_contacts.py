"""Run after make -C src, with all six packs installed. Requires Pillow."""
import os
from pathlib import Path
import shlex
import subprocess
import tempfile

from PIL import Image, ImageChops

ROOT = Path(__file__).resolve().parents[2]
PACKS = ('dos', 'mac_native_full', 'sands_time', 'mac_prince', 'snes_alt', 'snes')


def render(work):
    src = ROOT / 'src'
    line = next(x for x in (src / 'Makefile').read_text().splitlines() if x.startswith('OBJ ='))
    objects = [src / name for name in line.split('=', 1)[1].split()]
    flags = shlex.split(subprocess.check_output(
        ['pkg-config', '--cflags', '--libs', 'sdl2', 'SDL2_image'], text=True))
    binary = work / 'test'
    subprocess.run(['gcc', '-D_GNU_SOURCE=1', '-std=c99', '-Wall', '-I', src,
                    Path(__file__).with_suffix('.c'), *objects, '-Wl,--wrap=check_quick_op',
                    '-o', binary, *flags, '-lm'], check=True)
    for pack in PACKS:
        folder = work / pack
        folder.mkdir()
        env = dict(os.environ, HOME=str(folder), SDLPOP_SAVE_PATH=str(folder), SDL_VIDEODRIVER='dummy',
                   SDL_AUDIODRIVER='dummy', SDL_RENDER_DRIVER='software', CONTACT_DIR=str(folder),
                   CONTACT_PACK=pack)
        result = subprocess.run([binary, 'megahit', '1', 'mute', 'seed=1', 'graphics=' + pack],
                                cwd=ROOT, env=env, check=True, timeout=90, stdout=subprocess.PIPE)
        trace = [line for line in result.stdout.splitlines() if line.startswith(b'pose ')]
        if pack == 'dos':
            reference = trace
        assert trace == reference, (pack, 'movement changed')
        print(pack, len(trace), 'poses match DOS')


def actor(folder, tag, left, frame):
    def read(name, num):
        with Image.open(folder / f'{name}-{left}-{num}.png') as im:
            return im.convert('RGB').crop((230, 64, 450, 260))

    scene = {'grab': 0, 'climb': 0, 'wall': 2, 'turn': 2, 'flat': 3}.get(tag, 1)
    return ImageChops.difference(read(tag, frame), read('empty', scene))


def bounds(im, top=64, bottom=260):
    rect = im.crop((0, top - 64, im.width, bottom - 64)).getbbox()
    if rect:
        x, y, u, v = rect
        return x + 230, y + top, u + 229, v + top - 1


def verify(work):
    for pack in PACKS:
        native = pack in ('mac_native_full', 'sands_time')
        # Physical rows in the middle storey. The native top surface and
        # front are six pixels above DOS. Compare against visible pixels,
        # independently of objtable offsets, image margins and SHPD origins.
        lift = 6 if native else 0
        sole, lip, grip = 237 - lift, 132 - lift, 108 - lift
        for left in (0, 1):
            def check(tag, frame):
                return actor(work / pack, tag, left, frame)

            for frame in (79, 80, *range(87, 100), 135, 136):
                im = check('grab' if frame < 135 else 'climb', frame)
                if left:
                    top = bounds(im)[1]
                    target = grip + (10 if frame == 79 else 0)
                    assert abs(top - target) <= (2 if pack == 'dos' or frame == 79 else 0), (pack, frame, top)
                    if frame != 79:
                        x, _, u, _ = bounds(im, top, top + 3)
                        assert x <= 345 and u >= 339, (pack, frame, x, u)
                else:
                    # Foreground can cover the fingers. No daylight is
                    # allowed between the lip and the exposed forearm.
                    assert bounds(im, lip, lip + 1), (pack, frame, 'detached arm')

            for tag, frame in [('edge', 15), ('stop', 55), ('stop', 56), ('step', 117),
                               ('jump', 38), ('jump', 39)]:
                im = check(tag, frame)
                assert bounds(im)[3] == sole, (pack, left, tag, frame, 'wrong foot plane')
                # The toe testing the void may overhang. The supporting
                # foot has to remain on the sloping top at takeoff.
                x, _, u, _ = bounds(im, sole - 1, sole + 1)
                if (tag, frame) == ('stop', 55):
                    assert abs((x if left else u) - (342 if left else 357)) <= 2, (pack, left, x, u)
                if tag == 'jump':
                    target = (352 if left else 347)
                    assert abs((x + u) / 2 - target) <= 3, (pack, left, frame, x, u)
                if tag == 'edge' or tag == 'jump':
                    assert (u >= 348 if left else x <= 353), (pack, left, tag, frame)
            assert bounds(check('flat', 15))[3] == 237, (pack, 'flat floor moved')
            for tag, target in [('wall', 350), ('turn', 356)]:
                box = bounds(check(tag, 15))
                if left:
                    assert abs(box[0] - target) <= 2 and box[3] == sole, (pack, tag, box)
                else:
                    assert box is None, (pack, tag, 'leaks through foreground wall')
        print(pack, 'passed both directions')


if __name__ == '__main__':
    with tempfile.TemporaryDirectory() as tmp:
        render(Path(tmp))
        verify(Path(tmp))
