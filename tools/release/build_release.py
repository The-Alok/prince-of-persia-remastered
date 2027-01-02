#!/usr/bin/env python3
"""Package Windows/Linux release downloads; source is provided at the matching Git tag."""
import argparse
import gzip
import hashlib
import io
import json
from pathlib import Path
import platform
import re
import subprocess
import tarfile
import zipfile
from build_updater import build_updater

ROOT = Path(__file__).resolve().parents[2]
VERSION = re.search(r'^#define REMASTERED_VERSION "([^"]+)"', (ROOT/'src/config.h').read_text(), re.M)[1]


def digest(data):
    return hashlib.sha256(data).hexdigest()


def command(*args):
    return subprocess.check_output(args, cwd=ROOT, text=True, stderr=subprocess.STDOUT)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--platform', choices=['linux', 'windows'], default='linux')
    parser.add_argument('--linux-runtime', type=Path, default=ROOT/'.build/linux/runtime')
    parser.add_argument('--windows-runtime', type=Path, default=ROOT/'.build/windows/runtime')
    parser.add_argument('--output', type=Path, default=ROOT/'dist')
    parser.add_argument('--source-ref', help='exact source commit/tag; defaults to HEAD in a Git checkout')
    parser.add_argument('--local', action='store_true', help='Label an unpublished workspace build without a commit link')
    args = parser.parse_args()
    if args.local and args.source_ref:
        parser.error('--local and --source-ref are mutually exclusive')
    if not re.fullmatch(r'\d+\.\d+\.\d+(?:-beta\.[1-9]\d*)?', VERSION):
        raise SystemExit('Expected a public semantic release version.')
    source_ref = args.source_ref
    if not source_ref and not args.local:
        if not (ROOT/'.git').exists():
            raise SystemExit('Pass --source-ref with the matching source commit/tag when packaging a source export.')
        source_ref = command('git', 'rev-parse', 'HEAD').strip()
    if 'graphics_pack = mac_native_full' not in (ROOT/'SDLPoP.ini').read_text():
        raise SystemExit('Macintosh Classic must be the preferred pack in the configuration.')
    contents = {}
    executable_names = set()

    def add(path, relative=None):
        if path.is_file():
            contents[relative or path.relative_to(ROOT).as_posix()] = path.read_bytes()

    # Explicit public-document list: ignored local development notes must not
    # enter downloads merely because they still exist in the working tree.
    for name in ('SDLPoP.ini', 'COPYING', 'README.md', 'CREDITS.md', 'README.upstream.md', 'doc/BUILD.md'):
        add(ROOT/name)
    for name in ('gameplay-level1-mac.png', 'gameplay-mac.png',
                 'dos-dungeon.png', 'dos-palace.png', 'crimson-dungeon.png', 'crimson-palace.png',
                 'emerald-dungeon.png', 'emerald-palace.png', 'midnight-dungeon.png', 'midnight-palace.png',
                 'packs.gif', 'welcome.png', 'graphics-manager.png',
                 'sands-dungeon.png', 'sands-palace.png', 'sands-hall.png',
                 'launcher-type.png', 'launcher-type.LICENSE'):
        if not (ROOT/'doc/images'/name).is_file():
            raise SystemExit(f'Missing preview asset: {name}')
        add(ROOT/'doc/images'/name)
    for name in ('COPYING.LIB', 'PROVENANCE'):
        add(ROOT/'src/third_party/libxad'/name, 'licenses/libxad/'+name)
    # The launcher contains the importer. Python tools stay in the source tree;
    # neither an interpreter nor the player's generated Mac pack is bundled.
    # A checked inventory prevents local Mac imports/dumps (or user mods) from
    # leaking into an archive, even if they sit beside the bundled resources.
    for line in (ROOT/'tools/release/bundled_data.sha256').read_text().splitlines():
        if not line or line.startswith('#'):
            continue
        expected, relative = line.split(maxsplit=1)
        path = ROOT/relative
        if not path.resolve().is_relative_to((ROOT/'data').resolve()):
            raise SystemExit(f'Invalid bundled-data path: {relative}')
        if path.suffix.lower() in ('.pak', '.ppr') and relative != 'data/res_dos.pak':
            raise SystemExit(f'Optional graphics pack in release inventory: {relative}')
        if path.name.startswith(('res_mac_native', 'res_mac_color')) or '_macgroup' in path.name:
            raise SystemExit(f'Macintosh import cannot be bundled: {relative}')
        if digest(path.read_bytes()) != expected:
            raise SystemExit(f'Bundled DOS Classic data changed: {relative}')
        add(path)
    for name in ('mods/mods.txt', 'replays/replays.txt'):
        add(ROOT/name)
    metadata = {'version': VERSION, 'platform': f'{args.platform}-x86_64',
                'source': 'Local workspace (unpublished)' if args.local else f'https://github.com/The-Alok/prince-of-persia-remastered/tree/{source_ref}',
                'upstream': 'https://github.com/NagyD/SDLPoP',
                'graphics_reference': 'https://github.com/chanunnaki/SDLPoP-PSP',
                'bundled_graphics': ['dos'],
                'optional_graphics': 'https://prince-remastered-packs.pages.dev/',
                'live_full_game_and_steam_deck_tests': 'pending; build/startup checks are separate from native playthrough testing'}
    if args.platform == 'linux':
        if platform.system() != 'Linux' or platform.machine() != 'x86_64':
            raise SystemExit('Linux x64 packaging requires a Linux x64 build host.')
        runtime = args.linux_runtime.resolve()
        binaries = [runtime/'prince', runtime/'runtime/prince-engine']
        lib = runtime/'runtime/lib'
        bundled = ['libSDL2-2.0.so.0','libSDL2_image-2.0.so.0','libcrypto.so.3','libpng16.so.16','libz.so.1']
        if not all(p.is_file() for p in binaries+[lib/name for name in bundled]):
            raise SystemExit('Build the portable runtime with tools/release/build_linux.py first.')
        if f'v{VERSION}' not in command(str(binaries[0]), '--version'):
            raise SystemExit('Rebuild the portable runtime with the current version.')
        for path in binaries + [lib/name for name in bundled]:
            add(path, path.relative_to(runtime).as_posix())
        for name in ('SDL2','SDL2_image','libssl3','libpng16-16','zlib1g','Apache-2.0'):
            path = runtime/'licenses'/(name+'.txt')
            if not path.is_file():
                raise SystemExit(f'Missing license {name}')
            add(path, 'licenses/'+path.name)
        add(ROOT/'tools/release/launch.sh', 'launch.sh')
        executable_names.update(('prince', 'runtime/prince-engine', 'launch.sh'))
        core = {'libc.so.6','libdl.so.2','libpthread.so.0','libm.so.6','librt.so.1'}
        for binary in binaries:
            dependencies = command('ldd', str(binary))
            if 'not found' in dependencies:
                raise SystemExit('Unresolved runtime library.')
            for line in dependencies.splitlines():
                if ' => ' not in line:
                    continue
                name, location = line.strip().split(' => ', 1)
                if name in core:
                    continue
                if name not in bundled or not location.startswith(str(lib/name)+' ('):
                    raise SystemExit(f'Unexpected external dependency: {line}')
        info = ''.join(command('readelf','--version-info',str(p)) for p in binaries+[lib/n for n in bundled])
        versions = sorted(set(re.findall(r'GLIBC_([0-9.]+)', info)),key=lambda value: tuple(map(int,value.split('.'))))
        if tuple(map(int,versions[-1].split('.'))) > (2,36):
            raise SystemExit(f'Build against an older Linux sysroot. Found GLIBC_{versions[-1]}.')
        metadata.update(required_glibc_symbol_versions=versions, bundled_sdl_libraries=True,
                        bundled_libraries=bundled)
    else:
        runtime = args.windows_runtime.resolve()
        binary = runtime/'prince.exe'
        if not binary.exists() or binary.read_bytes()[:2] != b'MZ':
            raise SystemExit('Build the Windows runtime first with build_windows.py.')
        report = runtime/'BUILD_INFO_WINDOWS.json'
        if not (runtime/'runtime/prince-engine.exe').is_file() or not report.is_file() or json.loads(report.read_text()).get('version') != VERSION:
            raise SystemExit('Rebuild the Windows launcher and engine for this version with build_windows.py.')
        for path in runtime.rglob('*'):
            if path.is_file():
                relative = path.relative_to(runtime)
                if path.name in ('prince.exe', 'BUILD_INFO_WINDOWS.json') or relative.as_posix() == 'runtime/prince-engine.exe' or path.suffix.lower() == '.dll' or relative.parts[0] == 'licenses':
                    add(path, relative.as_posix())
        contents['launch.bat'] = b'@echo off\r\ncd /d "%~dp0"\r\nstart "" "%~dp0prince.exe" %*\r\n'
        metadata.update(bundled_runtime='See BUILD_INFO_WINDOWS.json and licenses/', native_windows_playtest='pending')
    updater = build_updater(args.platform, runtime)
    relative = updater.relative_to(runtime).as_posix()
    add(updater,relative)
    executable_names.add(relative)
    add(runtime/'licenses/Go.txt','licenses/Go.txt')
    contents['runtime/version.txt'] = (VERSION+'\n').encode()
    packs = {name for name in contents if name.lower().endswith(('.pak', '.ppr'))}
    if packs != {'data/res_dos.pak'}:
        raise SystemExit(f'Expected only DOS Classic in release, got {packs}')
    contents['BUILD_INFO.json'] = (json.dumps(metadata, indent=2)+'\n').encode()
    contents['SHA256SUMS'] = ''.join(f'{digest(contents[name])}  {name}\n' for name in sorted(contents)).encode()
    base = f'prince-of-persia-remastered-v{VERSION}-{args.platform}-x86_64'
    args.output.mkdir(parents=True, exist_ok=True)
    archive = args.output/(base+('.zip' if args.platform == 'windows' else '.tar.gz'))
    with archive.open('xb') as raw:
        if args.platform == 'windows':
            with zipfile.ZipFile(raw, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as target:
                for name in sorted(contents):
                    entry = zipfile.ZipInfo(f'{base}/{name}', (2026,1,1,0,0,0))
                    entry.compress_type = zipfile.ZIP_DEFLATED
                    entry.external_attr = 0o644 << 16
                    target.writestr(entry, contents[name])
        else:
            with gzip.GzipFile(filename='', mode='wb', fileobj=raw, mtime=0) as compressed:
                with tarfile.open(fileobj=compressed, mode='w|') as target:
                    for name in sorted(contents):
                        entry = tarfile.TarInfo(f'{base}/{name}')
                        entry.size = len(contents[name])
                        entry.mode = 0o755 if name in executable_names else 0o644
                        target.addfile(entry, io.BytesIO(contents[name]))
    archive.with_name(archive.name+'.sha256').write_text(f'{digest(archive.read_bytes())}  {archive.name}\n')
    print(f'{archive}\n{len(contents)} files, {archive.stat().st_size:,} bytes')


if __name__ == '__main__':
    main()
