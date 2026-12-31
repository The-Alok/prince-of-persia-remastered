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
        '.DE.6',  # damaged slots must not unlock Continue or Load game
        '.E.E*',  # paused live room and protected pack switches
        '.DE.E.DDLDDDLLDDE..LE.BB.UE.E|',  # restore after disabling assists and ambience
        '.DDE.E{', '.DDE.E}', '.DDE.I.E>', '.DDE.O', '.DDE.UE<',
        ".E.E$",  # unlocks and transient notices
        ".UUE.DE.L.k",  # existing statistics in a fresh process
        ".DE.E.DDDDDDL.uBB.UE.E;",  # silent unlocks
        ".UUE.DE.iR.jB.B.UUUE.E=",  # main menu statistics and lifetime counters
        ".UUE.DE.l",  # reopen stats from a second process with a Continue slot
        ".E.E:",  # damaged statistics are never overwritten
        ".DE.E.DDDDDLR.xBB.UE.E+",  # environmental audio volume
        ".DE.DDE.DDDDDDDDLR.tDR.vDLR.wDLR.zDR.BB.UE.E&",  # lighting and character shadows in Visuals
        ".E.E#",  # exploration map
        '.UUE.E.aR.bR.cB.B.UUUE.E?',  # guide from main menu, then F1 in game
        '.E.E^',  # rewind during the real level loop
        '.DE.E.DDLR.NBB.UE.E~',  # toggle assists and enter Remastered
        '.DE.DDDDE.8%.W.QLB.B.UE.E%',  # edit the south button and test hotplug
        '.E.UE1', '.E.DDE4', '.E.DDDE0', '.E.VE2', '.E.DE3', '.DDE.UZE@',
        '.MDE.SDDE.RGBB.DDE.DDDE.CB.B.UUUE.E.PDE.SDDE.9BB.DDE..TB.B',  # settings, pack switch, cancel restart
        '.HE!',                 # Continue
        '.DDE.AE!',             # Load game
        '.DE.E.PUE..LE.HE!',     # new game, return to main menu, Continue
        '.DDDDDE.DDEI',              # original intro
        'JK!',                  # gamepad A on Continue
    ]
    scripts += ['.DDE.'+'D'*i+'E[' for i in range(14)]
    for keys in scripts:
        isolated = {'6':'invalid-slots','|':'reset','*':'preview','{':'trial-back','}':'bad-trials','[':'trial-levels','>':'trials','O':'trials','<':'final','$':'badges','k':'badges',';':'silent','=':'statistics','l':'statistics',':':'damaged','+':'audio','&':'torchlight', '#':'map', '~':'assist', '^':'rewind', '?':'guide', '@':'3'}
        saves = work/isolated.get(keys[-1], keys[-1] if keys[-1].isdigit() else 'campaign')
        # The engine locates SDLPoP.cfg under HOME independently of save slots.
        (saves/'.SDLPoP').mkdir(parents=True, exist_ok=True)
        if keys.endswith('6'):
            for n in (1,7):
                (saves/f'PPR-SLOT-{n}.SAV').write_bytes(b'truncated')
        if keys.endswith('}'):
            (saves/'PPR-TRIALS.DAT').write_bytes(b'unknown')
        if keys.endswith(':'):
            (saves/'PPR-STATS.DAT').write_bytes(b'damaged')
        env = dict(os.environ, HOME=str(saves), SDLPOP_SAVE_PATH=str(saves), SDL_VIDEODRIVER='dummy',
                   SDL_AUDIODRIVER='dummy', SDL_RENDER_DRIVER='software',
                   MENU_OUTPUT=str(out), MENU_INPUT=keys)
        if keys.endswith('['):
            env['TRIAL_TEST_LEVEL']=str(keys.count('D')-1)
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
