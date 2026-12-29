#!/usr/bin/env python3
"""Paints art/loading/screen.png over the loading screen of the tape.
Needs Pillow, numpy and SPECTRUM_ROM. Then: tools/masks.py palette loading
art/loading/screen.png, and tools/masks.py make loading."""
import os
import sys

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.dirname(HERE)]
import paint  # noqa: E402
import tape  # noqa: E402

m = np.frombuffer(tape.memory(), np.uint8)[:6912]
y, x = np.mgrid[0:192, 0:256]
ink = (m[(y & 0xC0) << 5 | (y & 7) << 8 | (y & 0x38) << 2 | x >> 3] >> (7 - (x & 7)) & 1).astype(bool)
attr = m[6144 + (y >> 3) * 32 + (x >> 3)]
front, back = attr & 7, attr >> 3 & 7

palette, ramps = [(0, 0, 0)], {}


def ramp(name, *stops, n=8):
    levels = []
    for a, b in zip(stops, stops[1:]):
        levels += paint.mix(a, b, n)[1 if levels else 0:]
    ramps[name] = (len(palette), len(levels))
    palette.extend(paint.rgb(*c) for c in levels)


ramp(1, (0, 0, 1), (0, 1, 6), (3, 5, 7))
ramp(2, (1, 0, 0), (6, 1, 0), (7, 5, 3))
ramp(3, (1, 0, 1), (6, 0, 6), (7, 5, 7))
ramp(4, (0, 1, 0), (1, 5, 1), (6, 7, 2))
ramp(5, (0, 1, 2), (0, 5, 6), (6, 7, 7))
ramp(6, (2, 1, 0), (6, 4, 0), (7, 7, 4))
ramp(7, (1, 1, 2), (4, 4, 5), (7, 7, 7))
ramp('sky', (0, 0, 2), (3, 1, 4), (7, 3, 2), (7, 6, 2), n=10)
ramp('ground', (2, 1, 0), (0, 2, 0), n=6)

shade = paint.density(ink)
out = np.zeros((192, 256), np.uint8)
light = .82 + .3 * (1 - y / 191.)                       # the sky lights things from above
for c in range(1, 8):
    first, n = ramps[c]
    out = np.where(front == c, first + np.clip(shade * light * n, 0, n - 1).astype(np.uint8), out)
# the title plate has dark letters on a bright paper
plate = back != 0
first, n = ramps[6]
out = np.where(plate, np.where(ink, 0, first + np.clip((.95 - .35 * (y / 70.)) * n, 0, n - 1).astype(np.uint8)), out)
# behind everything: the sky, then the ground
logos = (y < 48) & ((x < 48) & ((y < 40) | (x >= 30)) | (x >= 208))
for c in range(1, 8):                                   # small letters keep their edges
    first, n = ramps[c]
    out = np.where(logos & (front == c), np.where(ink, first + n - 4 - (y & 7) // 3, 0), out)
open_ = np.where(logos, ~ink, paint.gaps((shade > .12) | plate | logos, 90)) & ~ink & ~plate | (front == 0) & ~plate
first, n = ramps['sky']
sky = first + np.clip((y / 176.) ** 1.3 * n, 0, n - 1).astype(np.uint8)
out = np.where(open_ & (y < 176), sky, out)
first, n = ramps['ground']
out = np.where(open_ & (y >= 176), first + np.clip((y - 176) / 16. * n, 0, n - 1).astype(np.uint8), out)

im = Image.fromarray(out.astype(np.uint8), 'P')
palette += [(0, 0, 0)] * (256 - len(palette))
palette[227] = (255, 0, 255)
im.putpalette(sum((list(c) for c in palette), []))
os.makedirs(os.path.join(HERE, '../../art/loading'), exist_ok=True)
im.save(os.path.join(HERE, '../../art/loading/screen.png'))
