#!/usr/bin/env python3
"""The masks of the 32x32 things.

things.py make    gfx/things/NAME.msk and NAME.nxp from art/things/NAME.png
things.py png     art/things/NAME.png from the mask, the palette and the tape
things.py check   compares each PNG with what the mask and the tape give

The game's pictures are scrambled on the tape and in an order that
gfx/pictures.json cannot describe. So the game first makes the memory of the
original, and then XORs these masks over it. A mask has 512 bytes: 4 bits for
each pixel, the left one high. A pixel is its colour XOR 15 where the original
has a set bit. tools/shapes.py has the pictures of the tape.
A palette has 16 colours of 2 bytes, as the framework writes them.

Needs Pillow, and SPECTRUM_ROM with the path of a 48K ROM."""
import os
import sys

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
TOP = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import shapes  # noqa: E402
import tape  # noqa: E402

ART, GFX = os.path.join(TOP, 'art/things'), os.path.join(TOP, 'gfx/things')
SIDE = 32


def read(path):
    with open(path, 'rb') as f:
        return f.read()


def write(path, data):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, 'wb') as f:
        f.write(data)


def originals():
    """{name: 1024 values of 0 or 15}"""
    return {n: [15 * v for v in ink] for n, (ink, _) in shapes.shapes(tape.memory()).items()}


def level(v):
    return (v * 7 + 127) // 255


def entry(r, g, b):
    r, g, b = level(r), level(g), level(b)
    return bytes((r << 5 | g << 2 | b >> 1, b & 1))


def pack(pixels):
    return bytes(a << 4 | b for a, b in zip(pixels[::2], pixels[1::2]))


def unpack(data):
    return [v for x in data for v in (x >> 4, x & 15)]


def from_png(name):
    im = Image.open(os.path.join(ART, name + '.png'))
    if im.mode != 'P' or im.size != (SIDE, SIDE):
        sys.exit(f'{name}.png is not a palette PNG of {SIDE}x{SIDE}')
    pixels, colours = list(im.tobytes()), im.getpalette()
    if max(pixels) > 15:
        sys.exit(f'{name}.png uses colours above 15')
    return pixels, b''.join(entry(*colours[3 * c:3 * c + 3]) for c in range(16))


def main():
    if len(sys.argv) != 2 or sys.argv[1] not in ('make', 'png', 'check'):
        sys.exit(__doc__)
    wrong = 0
    for name, original in originals().items():
        mask, palette = os.path.join(GFX, name + '.msk'), os.path.join(GFX, name + '.nxp')
        if sys.argv[1] == 'make':
            pixels, colours = from_png(name)
            write(mask, pack([p ^ o for p, o in zip(pixels, original)]))
            write(palette, colours)
            continue
        pixels, colours = [m ^ o for m, o in zip(unpack(read(mask)), original)], read(palette)
        if sys.argv[1] == 'check':
            if (pixels, colours) != from_png(name):
                print(f'{name} differs')
                wrong += 1
            continue
        im = Image.new('P', (SIDE, SIDE))
        im.putdata(pixels)
        im.putpalette([(v * 255 + 3) // 7 for c in range(16) for v in
                       (colours[2 * c] >> 5, colours[2 * c] >> 2 & 7, (colours[2 * c] & 3) << 1 | colours[2 * c + 1])])
        os.makedirs(ART, exist_ok=True)
        im.save(os.path.join(ART, name + '.png'), transparency=0)
    print(f"{len(originals())} things, {wrong} wrong")
    sys.exit(bool(wrong))


main()
