"""Run after make -C src, with all six packs installed. Requires Pillow."""
import argparse
import os
from pathlib import Path
import shlex
import subprocess
import tempfile

from PIL import Image, ImageChops

ROOT = Path(__file__).resolve().parents[2]
PACKS = ('dos', 'mac_native_full', 'sands_time', 'mac_prince', 'snes_alt', 'snes')


def render(work, motion):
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
        if motion:
            env['CONTACT_MOTION'] = '1'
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

    scene = {'grab': 0, 'climb': 0, 'descend': 0, 'wall': 2, 'turn': 2, 'flat': 3,
             'pivot': 3, 'careful': 3, 'stoop': 3, 'hop': 3, 'rise': 3, 'up': 3,
             'gap': 4}.get(tag.removesuffix('-sword'), 1)
    return ImageChops.difference(read(tag, frame), read('empty', scene))


def bounds(im, top=64, bottom=260):
    rect = im.crop((0, top - 64, im.width, bottom - 64)).getbbox()
    if rect:
        x, y, u, v = rect
        return x + 230, y + top, u + 229, v + top - 1


def check_climb(check, pack, suffix=''):
    # Compare physical screen coordinates against the empty room. The
    # fixture crop starts at (230, 64) and the exposed tile at x=320.
    def changed(im, x, y, u, v):
        return im.crop((x - 230, y - 64, u - 230, v - 64)).getbbox()

    probes = {140: (354, 112, 358, 120), 141: (362, 107, 368, 120), 142: (359, 104, 362, 108)}
    if pack == 'mac_native_full':
        im = check('climb', 137)
        assert changed(im, 346, 94, 355, 99), 'turban too low'
        assert changed(im, 347, 108, 352, 110) == (0, 0, 5, 2), 'elbow cut off'
        assert not changed(im, 353, 108, 357, 120), 'shirt through stone'
        for tag in ('climb', 'descend'):
            im = check(tag, 138)
            assert changed(im, 352, 104, 354, 107) == (0, 0, 2, 3), (tag, 'shoulder cut off')
            assert not changed(im, 350, 107, 355, 115), (tag, 'shirt through stone')
        im = check('climb', 139)
        assert changed(im, 353, 107, 354, 113) == (0, 0, 1, 6), 'shirt hem cut off'
        assert not changed(im, 350, 113, 354, 120), 'waist through stone'
    if pack == 'sands_time':
        probes.update({143: (346, 110, 347, 114), 144: (344, 109, 347, 114)})
        # Frame 137 only plays on ascent. The crown and shoulder should
        # clear the slope, while the torso stays behind the paving.
        im = check('climb' + suffix, 137)
        assert changed(im, 346, 94, 355, 99), (suffix, 'head too low')
        assert changed(im, 350, 108, 354, 110) == (0, 0, 4, 2), (suffix, 'shoulder cut off')
        assert not changed(im, 354, 114, 359, 120), (suffix, 'torso through stone')
        for tag in ('climb' + suffix, 'descend' + suffix):
            im = check(tag, 138)
            assert changed(im, 353, 107, 355, 110) == (0, 0, 2, 3), (tag, 'arm cut off')
            assert not changed(im, 350, 112, 355, 120), (tag, 'torso through stone')
        # 139 occurs only on ascent. Require a planted palm on the paving
        # and no disconnected fingertips underneath the front lip.
        im = check('climb' + suffix, 139)
        assert not changed(im, 361, 126, 382, 135), (suffix, 'hand below ledge')
        assert changed(im, 372, 113, 381, 120), (suffix, 'missing planted hand')
    for tag in ('climb' + suffix, 'descend' + suffix):
        for frame, box in probes.items():
            im = check(tag, frame)
            assert not changed(im, *box), (pack, tag, frame, 'leg through stone')
            assert bounds(im, 85, 98), (pack, tag, frame, 'missing torso')


def check_left_elbow(check):
    # Physical room pixels. The folded elbow lands on the bevel. The
    # paving below it must match the empty room, including on descent.
    for suffix in ('', '-sword'):
        for tag, frame, elbow, clear in (
                ('climb', 138, (335, 107, 339, 110), (327, 112, 346, 118)),
                ('descend', 138, (335, 107, 339, 110), (327, 112, 346, 118)),
                ('climb', 139, (332, 108, 336, 111), (330, 115, 343, 130))):
            im = check(tag + suffix, frame)
            x, y, u, v = elbow
            assert im.crop((x-230, y-64, u-230, v-64)).getbbox() == (0, 0, 4, 3), (
                tag, suffix, frame, 'missing left elbow')
            x, y, u, v = clear
            assert not im.crop((x-230, y-64, u-230, v-64)).getbbox(), (
                tag, suffix, frame, 'exposed left forearm or hand')


def check_ground(folder, left, sole):
    # Exercise real room occlusion at all three heights. Use the DOS
    # silhouette depths for guards. Sands centers the Prince's boots
    # three physical pixels nearer the front of the same surface.
    with Image.open(folder / f'bare-{left}-0.png') as im:
        empty = im.convert('RGB')
    for row in range(3):
        for frame, depth in [(15, 0), (158, 2), (166, 2), (185, 8)]:
            with Image.open(folder / f'floor{row}-{left}-{frame}.png') as im:
                box = ImageChops.difference(empty, im.convert('RGB')).getbbox()
            expected = sole + (row - 1) * 126 + depth
            if folder.name == "sands_time" and frame != 15:
                expected -= 3
            assert box and box[3] - 1 == expected, (folder.name, left, row, frame, box, expected)


def check_sands_motion(check, left, sole):
    # Follow the top eight physical rows of hair in the actual turn
    # and normal 11-unit step. Include standing at both ends.
    def crown(im):
        top = bounds(im)[1]
        x, _, u, _ = bounds(im, top, top + 8)
        return (x + u) / 2

    for tag, frames in [('pivot', range(45, 53)), ('careful', range(121, 133))]:
        last = crown(check('flat', 15))
        for frame in (*frames, 15):
            im = check(tag, frame)
            assert bounds(im)[3] == sole, (tag, left, frame, 'floating boot')
            x = crown(im)
            assert abs(x - last) <= 7, (tag, left, frame, 'head jumped', last, x)
            if tag == 'careful':
                # The first pose transfers weight in place before dx(1).
                progress = last - x if left else x - last
                if frame == 121:
                    assert progress == 0, (left, frame, 'shifted before first step')
                else:
                    assert progress > 0, (left, frame, 'step reversed')
            last = x

    for tag, frames in [('stoop', (107, 108, 109)), ('hop', (110, 111, 112, 108, 109)),
                        ('rise', range(110, 120))]:
        for frame in frames:
            for suffix in ('', '-sword'):
                im = check(tag + suffix, frame)
                assert bounds(im)[3] == sole, (tag + suffix, left, frame, 'floor contact')

    # The right lip hides the fingers. Both views show the lower legs.
    centers = []
    for frame in range(87, 100):
        im = check('grab', frame)
        if left:
            assert bounds(im, 102, 110) == (341, 102, 347, 109), (frame, 'grip slipped')
        legs = im.crop((0, 191 - 64, im.width, 215 - 64))
        xs = [x for y in range(legs.height) for x in range(legs.width)
              if legs.getpixel((x, y)) != (0, 0, 0)]
        centers.append(sum(xs) / len(xs))
    for a, b in zip(centers, centers[1:]):
        assert 0 < (b - a if left else a - b) < 11, (left, 'swing reversed', a, b)


def check_sands_rooms(folder):
    def read(tag, frame):
        with Image.open(folder / f'{tag}-1-{frame}.png') as im:
            return im.convert('RGB')

    # The side of the pillar was hiding most of the Prince on release.
    # Check both the amount of visible body and the unchanged front face.
    empty = read('pillar', 0)
    for frame in (136, 91, 81, 82):
        diff = ImageChops.difference(empty, read('pillar', frame))
        area = diff.crop((384, 252, 432, 360))
        assert sum(any(area.getpixel((x, y))) for y in range(area.height) for x in range(area.width)) > 800, (frame, 'occluded body')
        assert not diff.crop((336, 252, 374, 345)).getbbox(), (frame, 'pillar front')

    # Top-row ledge at physical x=64. Test the higher toe and the
    # lower boot separately against the two-column-per-row diagonal.
    standing = read('slope', 15)
    soles = ImageChops.difference(read('slope', 0), standing)
    for y in (105, 108):
        box = soles.crop((64, y, 128, y+1)).getbbox()
        assert box and box[0] >= 2*(119-y), (y, box, 'unsupported boot')
    # Check the actual wrist against the unarmed pose. The blade below
    # must still be visible, so dropping the accessory cannot pass.
    blade = ImageChops.difference(standing, read('bare-hand', 15))
    assert not blade.crop((106, 72, 110, 76)).getbbox(), 'hilt through palm'
    assert blade.crop((102, 79, 120, 98)).getbbox(), 'missing blade'


    # The right bevel on the single stone ends two columns earlier
    # on every successive scanline. Include both the toe and heel.
    stone = read('narrow', 0)
    for frame in (*range(121, 133), 15):
        diff = ImageChops.difference(stone, read('narrow', frame))
        assert diff.getbbox()[3] == 109, (frame, 'wrong sole height')
        for y in range(102, 109):
            boot = diff.crop((320, y, 448, y+1)).getbbox()
            if boot:
                assert 320 + boot[2] <= 384 + 2*(119-y), (frame, y, boot, 'right overhang')
    last = ImageChops.difference(stone, read('narrow', 15)).getbbox()[0]
    for frame in (*range(45, 53), 15):
        x = ImageChops.difference(stone, read('narrow-turn', frame)).getbbox()[0]
        assert abs(x-last) <= 14, (frame, 'turn jumped', last, x)
        last = x


def verify(work, motion):
    check_sands_rooms(work / "sands_time")
    for pack in PACKS:
        native = pack in ('mac_native_full', 'sands_time')
        # Physical rows in the middle storey. The native top surface and
        # front are six pixels above DOS. Compare against visible pixels,
        # independently of objtable offsets, image margins and SHPD origins.
        lift = 6 if native else 0
        sole, lip, grip = 237 - lift, 132 - lift, 108 - lift
        if pack == "sands_time":
            sole += 3
        for left in (0, 1):
            def check(tag, frame):
                return actor(work / pack, tag, left, frame)

            if motion and pack == 'sands_time':
                check_sands_motion(check, left, sole)

            check_ground(work / pack, left, sole)
            # Check the approach as well as the last stop pose. Both
            # jump scripts keep the feet on the floor until frame 78.
            for tag, frames in [('stop', (53, 54, 55, 56, 49, 50, 51, 52, 15)),
                                ('gap', range(67, 78)), ('up', range(67, 78)),
                                ('up', range(82 if native else 83, 86))]:
                for frame in frames:
                    assert bounds(check(tag, frame))[3] == sole, (pack, left, tag, frame, 'foot drift')
            if native:
                for frame in range(145, 150):
                    assert bounds(check('climb', frame))[3] == sole - 126, (pack, left, frame)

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

            if left and pack == 'sands_time':
                check_left_elbow(check)
            if native and not left:
                check_climb(check, pack)
                if pack == 'sands_time':
                    check_climb(check, pack, '-sword')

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
            assert bounds(check('flat', 15))[3] == sole, (pack, 'flat floor moved')
            for tag, target in [('wall', 350), ('turn', 356)]:
                box = bounds(check(tag, 15))
                if left:
                    assert abs(box[0] - target) <= 2 and box[3] == sole, (pack, tag, box)
                else:
                    assert box is None, (pack, tag, 'leaks through foreground wall')
        print(pack, 'passed both directions')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--motion', action='store_true', help='check the revised Sands motion pack')
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as tmp:
        render(Path(tmp), args.motion)
        verify(Path(tmp), args.motion)
