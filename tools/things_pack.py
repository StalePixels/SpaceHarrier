#!/usr/bin/env python3
"""things_pack.py: the masks and palettes of gfx/things, in the order of
shapes.ORDER, as assets for the build: gfx/things_a.msk, 512 bytes for each
of the first 32 things, gfx/things_b.msk for the rest, and gfx/things.nxp, 32 bytes for each. A runner has the palette of
player_0, so all of them are the same."""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import shapes  # noqa: E402

GFX = os.path.join(os.path.dirname(HERE), 'gfx')


def join(ending, size):
    out = b''
    for name in shapes.ORDER:
        with open(os.path.join(GFX, 'things', name + ending), 'rb') as f:
            data = f.read()
        if len(data) != size:
            sys.exit(f'{name}{ending} has {len(data)} bytes, not {size}')
        out += data
    return out


def write(name, data):
    with open(os.path.join(GFX, name), 'wb') as f:
        f.write(data)
    print(f'gfx/{name}: {len(data)} bytes')


masks = join('.msk', 512)
write('things_a.msk', masks[:16384])
write('things_b.msk', masks[16384:])
write('things.nxp', join('.nxp', 32))
