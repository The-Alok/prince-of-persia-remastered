#!/usr/bin/env python3
"""Build the portable x86-64 runtime separately from local development objects."""
import argparse
import concurrent.futures
import os
from pathlib import Path
import re
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[2]
SCOUT = Path.home()/'.local/share/Steam/steamapps/common/SteamLinuxRuntime/steam-runtime/usr'
TRIPLET = 'x86_64-linux-gnu'


def build(args):
    output = args.output.resolve()
    runtime = output/'runtime'
    lib = runtime/'lib'
    licenses = output/'licenses'
    lib.mkdir(parents=True, exist_ok=True)
    licenses.mkdir(exist_ok=True)
    root = args.sysroot.resolve()
    scout = args.scout.resolve()
    image = args.sdl_image.resolve()
    usr = root/'usr'
    libs = usr/'lib'/TRIPLET
    system = root/'lib'/TRIPLET
    sdl = 'libSDL2-2.0.so.0'
    img = 'libSDL2_image-2.0.so.0'
    shutil.copyfile(scout/'lib'/TRIPLET/sdl, lib/sdl)
    shutil.copyfile(scout/'share/doc/libsdl2-2.0-0/copyright', licenses/'SDL2.txt')
    shutil.copyfile(image/'LICENSE.txt', licenses/'SDL2_image.txt')
    for package, path in [('libssl3', libs/'libcrypto.so.3'), ('libpng16-16', libs/'libpng16.so.16'),
                          ('zlib1g', system/'libz.so.1')]:
        shutil.copyfile(path, lib/path.name)
        shutil.copyfile(usr/'share/doc'/package/'copyright', licenses/(package+'.txt'))
    shutil.copyfile(args.apache_license, licenses/'Apache-2.0.txt')
    # The scout build of SDL2 loads display, controller and audio backends on
    # demand. Build SDL_image with the game's codecs, avoiding desktop codecs.
    headers = output.parent/'include/SDL2'
    shutil.copytree(args.sdl_headers, headers, dirs_exist_ok=True)
    shutil.copyfile(image/'include/SDL_image.h', headers/'SDL_image.h')
    cc = [os.getenv('CC', '/usr/bin/gcc'), '-O2', '-std=c99', '-D_GNU_SOURCE=1',
          f'--sysroot={root}', f'-I{headers}', f'-I{headers.parent}',
          '-isystem', str(usr/'include'/TRIPLET)]
    ld = [f'-L{lib}', f'-L{libs}', f'-L{system}', f'-Wl,-rpath-link,{lib}:{system}',
          '-Wl,--disable-new-dtags', '-Wl,-z,origin']
    subprocess.run([*cc, '-fPIC', '-shared', '-DLOAD_PNG', '-DLOAD_BMP', '-Wl,-z,defs',
                    f'-Wl,-soname,{img}', '-Wl,-rpath,$ORIGIN',
                    *sorted((image/'src').glob('IMG*.c')), *ld, '-l:'+sdl, '-l:libpng16.so.16',
                    '-l:libz.so.1', '-lm', '-o', lib/img], check=True)
    names = re.search(r'^OBJ = (.*)$', (ROOT/'src/Makefile').read_text(), re.M)[1].split()
    launcher = ['launcher.o', 'mac_archive.o', 'mac_asset_import.o', 'pack_install.o']
    objects = output.parent/'objects'
    objects.mkdir(exist_ok=True)

    def compile_one(name):
        subprocess.run([*cc, '-Wall', '-c', ROOT/'src'/Path(name).with_suffix('.c'), '-o', objects/name], check=True)

    with concurrent.futures.ThreadPoolExecutor(max_workers=2) as pool:
        list(pool.map(compile_one, names+launcher))
    for binary, files, rpath, extra in [(output/'prince', launcher, '$ORIGIN/runtime/lib', ['-l:libcrypto.so.3']),
                                         (runtime/'prince-engine', names, '$ORIGIN/lib', [])]:
        subprocess.run([*cc, *(objects/name for name in files), *ld, '-Wl,-rpath,'+rpath,
                        '-l:'+img, '-l:'+sdl, *extra, '-lm', '-o', binary], check=True)
    print(output)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--sysroot', type=Path, default=Path('/'), help='Debian 12 root with development headers')
    parser.add_argument('--scout', type=Path, default=SCOUT, help='Steam Linux Runtime scout usr directory')
    parser.add_argument('--sdl-headers', type=Path, default=Path('/usr/include/SDL2'))
    parser.add_argument('--sdl-image', type=Path, required=True, help='Unpacked SDL2_image 2.8.12 source')
    parser.add_argument('--apache-license', type=Path, default=Path('/usr/share/common-licenses/Apache-2.0'))
    parser.add_argument('--output', type=Path, default=ROOT/'.build/linux/runtime')
    build(parser.parse_args())
