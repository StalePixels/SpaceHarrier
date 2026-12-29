#!/usr/bin/env python3
"""Paints the 32x32 things over the shapes on the tape: art/things/NAME.png,
and art/things.png with all of them beside the originals.

Each has 16 colours: index 0 is transparent, the rest are the thing's own. So
each is a 4-bit sprite. Needs Pillow, numpy and SPECTRUM_ROM."""
import os
import sys

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
TOP = os.path.dirname(os.path.dirname(HERE))
sys.path[:0] = [HERE, os.path.dirname(HERE)]
import paint  # noqa: E402
import shapes  # noqa: E402
import tape  # noqa: E402

# Materials: levels of dark, middle and light.
STONE = (1, 1, 2), (4, 4, 4), (7, 7, 6)
STEEL = (0, 1, 2), (2, 4, 5), (6, 7, 7)
BLUE = (0, 0, 2), (1, 2, 6), (5, 7, 7)
GREEN = (0, 1, 0), (1, 4, 1), (5, 7, 2)
LEAF = (0, 1, 1), (0, 4, 2), (4, 7, 3)
RED = (2, 0, 0), (6, 1, 0), (7, 5, 2)
GOLD = (2, 1, 0), (6, 4, 0), (7, 7, 3)
VIOLET = (1, 0, 2), (4, 1, 5), (7, 5, 7)
PINK = (2, 0, 1), (6, 2, 4), (7, 6, 6)
BROWN = (1, 0, 0), (4, 2, 1), (7, 5, 2)
CLOUD = (3, 4, 6), (6, 6, 7), (7, 7, 7)
FIRE = (3, 0, 0), (7, 2, 0), (7, 7, 2)
WHITE = (2, 2, 3), (5, 5, 6), (7, 7, 7)

# The main material, then others with the rows and columns where they are.
THINGS = {
    'mine': (GOLD,), 'mine_open': (GOLD,), 'explosion': (FIRE,), 'shot': (FIRE,),
    'mushroom': (RED, (GOLD, 15, 38, -6, 38)), 'bush': (LEAF,), 'tree': (BROWN, (LEAF, -14, 14, -6, 38)),
    'uriah': (VIOLET, (PINK, 20, 32, 10, 22)), 'uriah_joint': (VIOLET,),
    'jelly': (BLUE, (PINK, 21, 40, -6, 38)),
    'armour_open': (GOLD, (RED, 14, 26, 8, 24)), 'armour': (GOLD, (RED, 16, 26, 8, 24)),
    'ship_left': (STEEL, (RED, 0, 12, 18, 32)), 'ship_right': (STEEL, (RED, 0, 12, 0, 14)),
    'crab': (RED, (GOLD, 0, 14, 12, 20)), 'horned': (PINK, (GOLD, -12, 9, -6, 38)),
    'pod': (STEEL, (RED, 2, 13, 6, 26)),
    'bird_right': (VIOLET, (GOLD, 16, 36, 17, 36)), 'bird_left': (VIOLET, (GOLD, 16, 36, -4, 15)),
    'dragon_head': (GREEN, (GOLD, -12, 10, -6, 38)), 'dragon_scale': (GREEN,), 'dragon_neck': (GREEN,), 'horned_neck': (PINK,),
    'stone_face': (STONE,), 'rock': (BROWN,), 'cloud_a': (CLOUD,), 'cloud_b': (CLOUD,),
    'crystal': (BLUE,), 'pillar': (STONE,), 'trunk_a': (BROWN,), 'trunk_b': (BROWN,),
    'mammoth': (BROWN, (WHITE, 20, 32, 0, 12)), 'robot': (GREEN, (STEEL, 0, 10, 8, 24)),
}


def found():
    """{name: (ink, clear)} of every thing, 32x32."""
    return {n: tuple(np.array(v, bool).reshape(32, 32) for v in pair)
            for n, pair in shapes.shapes(tape.memory()).items()}


def runner(name, ink, clear):
    """The player: hair, skin, a red top, blue trousers. One palette for all."""
    colours, first = [(0, 0, 0), (0, 0, 1)], {}
    for key, stops, n in (('hair', GOLD, 3), ('skin', ((3, 1, 0), (6, 4, 2), (7, 6, 4)), 3), ('top', RED, 4), ('legs', BLUE, 4)):
        first[key] = len(colours), n
        colours += (paint.mix(stops[0], stops[1], 2) + paint.mix(stops[1], stops[2], n - 1)[1:])
    shade = paint.density(ink)
    y, x = np.mgrid[0:32, 0:32]
    rows = np.where(~clear.all(axis=1))[0]
    top = rows[0] if len(rows) else 0
    d = y - top
    if name == 'player_fall':                           # feet up, head down and to the left
        d = np.where((y > 9) & (y < 17) & (x < 16), 0, np.where(y < 14, 16, np.where(y < 20, 9, 16)))
    part = np.where(d < 7, 0, np.where(d < 16, 2, 3))
    width = np.abs(x - np.where(~clear, x, 0).sum(1)[:, None] / np.maximum(1, (~clear).sum(1))[:, None])
    part = np.where((d >= 8) & (d < 16) & (width > 5.5), 1, part)       # arms
    part = np.where((d >= 5) & (d < 7), 1, part)                         # neck
    out = np.zeros((32, 32), np.uint8)
    for k, key in enumerate(('hair', 'skin', 'top', 'legs')):
        at, n = first[key]
        out = np.where(part == k, at + np.clip(shade * n * (.8 if key == 'legs' else 1.1), 0, n - 1).astype(np.uint8), out)
    out = np.where(~ink & (shade < .3), np.where((part == 0) & (d > 0), first['hair'][0], 1), out)
    return np.where(clear, 0, out).astype(np.uint8), colours + [(0, 0, 0)] * (16 - len(colours))


def painted(name, ink, clear):
    if name.startswith('player'):
        return runner(name, ink, clear)
    main, *others = THINGS[name]
    n = 15 // (1 + len(others[:1]))
    stops = [main] + [o[0] for o in others[:1]]
    colours = [(0, 0, 0)]
    for s in stops:
        half = n // 2 + 1
        colours += paint.mix(s[0], s[1], half) + paint.mix(s[1], s[2], n - half + 1)[1:]
    shade = paint.density(ink)
    y, x = np.mgrid[0:32, 0:32]
    light = 1.12 - .010 * y - .006 * x                   # the sun is up and to the left
    step = np.clip(shade * light * (n - 1) + .5, 0, n - 1).astype(np.uint8)
    out = 1 + step
    for o in others[:1]:
        cy, cx = (o[1] + o[2] - 1) / 2, (o[3] + o[4] - 1) / 2
        inside = ((y - cy) / ((o[2] - o[1]) / 2)) ** 4 + ((x - cx) / ((o[4] - o[3]) / 2)) ** 4 <= 1.05
        out = np.where(inside, out + n, out)
    return np.where(clear, 0, out).astype(np.uint8), colours + [(0, 0, 0)] * (16 - len(colours))


def main():
    os.makedirs(os.path.join(TOP, 'art/things'), exist_ok=True)
    z, across = 4, 8
    sheet = Image.new('RGB', (across * 2 * 34 * z // 2 * 2, -(-len(shapes.ORDER) // across) * 34 * z), (90, 150, 220))
    for n, (name, (ink, clear)) in enumerate(found().items()):
        index, colours = painted(name, ink, clear)
        im = Image.fromarray(index, 'P')
        rgb = [paint.rgb(*c) for c in colours]
        im.putpalette(sum((list(c) for c in rgb), []) + [0] * 720)
        im.save(os.path.join(TOP, 'art/things', name + '.png'), transparency=0)
        ox, oy = n % across * 2 * 34 * z, n // across * 34 * z
        for k, px in enumerate((np.where(ink[..., None], 255, 0), np.array(rgb)[index])):
            a = Image.fromarray(px.astype(np.uint8) * np.ones((1, 1, 3), np.uint8))
            sheet.paste(a.resize((128, 128), 0), (ox + k * 34 * z, oy), Image.fromarray((~clear * 255).astype(np.uint8)).resize((128, 128), 0))
    sheet.save(os.path.join(TOP, 'art/things.png'))


main()
