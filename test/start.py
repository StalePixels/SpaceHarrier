#!/usr/bin/env python3
"""start.py RUN_FOLDER: is the loading screen on Layer 2 the painted one?
Reads the dump of start.scn, art/loading/screen.png and gfx/palettes."""
import os
import sys

from PIL import Image

TOP = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
run = sys.argv[1]
with open(os.path.join(run, 'dump-start-ram.bin'), 'rb') as f:
    ram = f.read()[:49152]
with open(os.path.join(run, 'dump-start-pal.bin'), 'rb') as f:
    palette = f.read()
want = Image.open(os.path.join(TOP, 'art/loading/screen.png')).tobytes()
with open(os.path.join(TOP, 'gfx/palettes/loading.nxp'), 'rb') as f:
    colours = f.read()
pixels = sum(a != b for a, b in zip(ram, want))
used = sorted(set(want))
wrong = [i for i in used if palette[2 * i:2 * i + 2] != colours[2 * i:2 * i + 2]]
print(f'pixels that differ: {pixels} of {len(want)}. Colours that differ: {wrong}')
sys.exit(bool(pixels or wrong))
