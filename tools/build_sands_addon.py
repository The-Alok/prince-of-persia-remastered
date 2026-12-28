#!/usr/bin/env python3
"""Build a local Sands add-on, referencing unchanged Mac resources by offset.

This is a packaging tool, not a license check. Review changed art before hosting.
"""
import argparse
import hashlib
from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parents[1]
ENTRY = struct.Struct('<16s4sHHHBBII')


def resources(data):
    magic, version, count = struct.unpack_from('<8sII', data)
    if (magic, version) != (b'POPSPAK1', 1) or count > 10000:
        raise ValueError('Invalid PAK')
    offset = 16 + count * ENTRY.size
    yield None, 0, data[:offset]
    for i in range(count):
        row = ENTRY.unpack_from(data, 16 + i * ENTRY.size)
        start, size = row[-2:]
        if start != offset or not size or start + size > len(data):
            raise ValueError('Invalid resource layout')
        yield row[:3], start, data[start:start+size]
        offset += size
    if offset != len(data):
        raise ValueError('Unexpected PAK length')


def build(base, target):
    old = {key: (pos, buf) for key, pos, buf in resources(base)}
    out = bytearray(b'PPRART01')
    # Each record is a source offset and a length. Offset 0 means literal
    # bytes. Copy matching suffixes too, e.g. original title pixel indices.
    for key, _, buf in resources(target):
        pos, prev = old.get(key, (0, b''))
        match = 0
        if pos and prev == buf:
            match = len(buf)
        elif pos and len(prev) == len(buf):
            for a, b in zip(reversed(prev), reversed(buf)):
                if a != b:
                    break
                match += 1
            if match < 16:
                match = 0
        literal = len(buf) - match
        if literal:
            out.extend(struct.pack('<II', 0, literal))
            out.extend(buf[:literal])
        if match:
            out.extend(struct.pack('<II', pos + literal, match))
    return out


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--base', type=Path, default=ROOT/'data/res_mac_native_full.pak')
    p.add_argument('--target', type=Path, default=ROOT/'data/res_sands_time.pak')
    p.add_argument('--output', type=Path, default=ROOT/'.build/pack-manager/sands-time.ppr')
    args = p.parse_args()
    base, target = args.base.read_bytes(), args.target.read_bytes()
    package = build(base, target)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    with args.output.open('xb') as f:
        f.write(package)
    for label, buf in [('base', base), ('target', target), ('package', package)]:
        print(label, len(buf), hashlib.sha256(buf).hexdigest())
    print(args.output)
