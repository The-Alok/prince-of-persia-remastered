"""Drive the game menus using Linux SDL dummy video in an isolated workspace."""
from pathlib import Path
import os, shlex, shutil, subprocess, tempfile

root = Path(__file__).resolve().parents[2]
src = root / 'src'
out = root / '.build/menus'
out.mkdir(parents=True, exist_ok=True)
line = next(x for x in (src/'Makefile').read_text().splitlines() if x.startswith('OBJ ='))
objects = [src/name for name in line.split('=', 1)[1].split()]
flags = shlex.split(subprocess.check_output(['pkg-config', '--cflags', '--libs', 'sdl2', 'SDL2_image'], text=True))
with tempfile.TemporaryDirectory() as tmp:
    work = Path(tmp)
    shutil.copytree(root/'data', work/'data')
    (work/'doc/images').mkdir(parents=True)
    shutil.copy2(root/'doc/images/launcher-type.png', work/'doc/images')
    ini = (root/'SDLPoP.ini').read_text().replace('start_minutes_left = 60', 'start_minutes_left = 37')
    (work/'SDLPoP.ini').write_text(ini)
    binary = work/'test'
    subprocess.run(['/usr/bin/gcc', '-D_GNU_SOURCE=1', '-std=c99', '-Wall', '-I', src,
                    Path(__file__).with_suffix('.c'), *objects, '-Wl,--wrap=check_quick_op',
                    '-Wl,--wrap=key_test_quit', '-Wl,--wrap=SDL_RenderPresent', '-o', binary, *flags, '-lm'], check=True)
    # Each script runs in a fresh process. Reopen the Adventure level autosave.
    scripts = [
        '.DDDE.E{', '.DDDE.E}', '.DDDE.I.E>', '.DDDE.O', '.DDDE.UE<',
        ".E.E$",  # unlocks and transient notices
        ".UUUE.L.k",  # existing statistics in a fresh process
        ".DDE.E.DDDDDDL.uBB.UUE.E;",  # silent unlocks
        ".UUUE.iR.jB.DDDE.E=",  # main menu statistics and lifetime counters
        ".UUUE.l",  # reopen stats from a second process with a Continue slot
        ".E.E:",  # damaged statistics are never overwritten
        ".DDE.E.DDDDDRR.xBB.UUE.E+",  # environmental audio volume
        ".DDE.DDE.DDDDDDDDR.tDR.vDR.wDR.zBB.UUE.E&",  # warm torchlight from Visuals
        ".E.E#",  # exploration map
        '.UUE.aR.bR.cB.DDE.E?',  # guide from main menu, then F1 in game
        '.E.E^',  # rewind during the real level loop
        '.DDE.E.DDR.NBB.UUE.E~',  # opt into assists and enter Remastered
        '.DDE.DDDDDE.W.QRB.B.UUE.E%',  # edit the south button and test hotplug
        '.E.UE1', '.E.DDE4', '.E.DDDE0', '.E.VE2', '.E.DE3', '.DDE.UZE@',
        '.MDE.ABDE.SDDE.RGBB.DDDE.CBUUUUUE.E.PDDDDDE..TB.B',  # settings, pack switch, cancel restart
        '.HE!',                 # Continue
        '.DDE.AE!',             # Load game
        '.DE.E.PUUE..LE.HE!',     # new game, return to main menu, Continue
        '.DDDDDEI',              # original intro
        'JK!',                  # gamepad A on Continue
    ]
    scripts += ['.DDDE.'+'D'*i+'E[' for i in range(14)]
    for keys in scripts:
        isolated = {'{':'trial-back','}':'bad-trials','[':'trial-levels','>':'trials','O':'trials','<':'final','$':'badges','k':'badges',';':'silent','=':'statistics','l':'statistics',':':'damaged','+':'audio','&':'torchlight', '#':'map', '~':'assist', '^':'rewind', '?':'guide', '@':'3'}
        saves = work/isolated.get(keys[-1], keys[-1] if keys[-1].isdigit() else 'campaign')
        saves.mkdir(exist_ok=True)
        if keys.endswith('}'):
            (saves/'PPR-TRIALS.DAT').write_bytes(b'unknown')
        if keys.endswith(':'):
            (saves/'PPR-STATS.DAT').write_bytes(b'damaged')
        env = dict(os.environ, HOME=tmp, SDLPOP_SAVE_PATH=str(saves), SDL_VIDEODRIVER='dummy',
                   SDL_AUDIODRIVER='dummy', SDL_RENDER_DRIVER='software',
                   MENU_OUTPUT=str(out), MENU_INPUT=keys)
        if keys.endswith('['):
            env['TRIAL_TEST_LEVEL']=str(keys.count('D')-2)
        subprocess.run([binary, 'mute'], cwd=work, env=env, check=True, timeout=20)
        if keys.endswith(':'):
            assert (saves/'PPR-STATS.DAT').read_bytes()==b'damaged'
        if keys.endswith('}'):
            assert (saves/'PPR-TRIALS.DAT').read_bytes()==b'unknown'
        if keys.endswith('>'):
            assert (saves/'PPR-TRIALS.DAT').exists()
            assert not list(saves.glob('*.SAV')) and not (saves/'PPR-STATS.DAT').exists()
        if keys.endswith('#'):
            assert (out/'map-start.png').read_bytes() == (out/'map-hidden.png').read_bytes()
    print('PASS: all 14 trial entries on the original levelset')
