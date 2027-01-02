#!/usr/bin/env python3
"""Cross-compile the standalone release updater. No Go runtime install is needed."""
import os
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]


def build_updater(platform, directory):
    suffix = '.exe' if platform == 'windows' else ''
    target = directory/'runtime'/('prince-update'+suffix)
    target.parent.mkdir(parents=True, exist_ok=True)
    env = dict(os.environ, CGO_ENABLED='0', GOOS=platform,
               GOARCH='arm64' if platform == 'darwin' else 'amd64')
    subprocess.run(['go', 'build', '-trimpath', '-buildvcs=false', '-ldflags=-s -w',
                    '-o', target.resolve(), '.'], check=True, cwd=ROOT/'tools/updater', env=env)
    goroot = Path(subprocess.check_output(['go', 'env', 'GOROOT'], text=True).strip())
    (directory/'licenses').mkdir(exist_ok=True)
    (directory/'licenses/Go.txt').write_bytes((goroot/'LICENSE').read_bytes())
    return target


if __name__ == '__main__':
    build_updater(sys.argv[1], Path(sys.argv[2]))
