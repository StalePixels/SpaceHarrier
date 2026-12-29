#!/usr/bin/env python3
"""Decodes every item of map.json from the tape in original/, and names each
byte of the file that is in no item. SPECTRUM_ROM has the path of a 48K ROM.
check.py SHEET.pgm also draws the pictures, one byte for each pixel."""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
import tape  # noqa: E402

M = tape.memory()
ARGUMENTS = {0xFE: 1, 0xFD: 2, 0xFB: 1, 0xF9: 1, 0xF6: 2, 0xF5: 1, 0xF3: 1, 0xF0: 1, 0xEF: 1,
             0xEC: 1, 0xEB: 1, 0xE3: 1, 0xE2: 1}
bad = []


def b(a):
    return M[a - 0x4000]


def w(a):
    return b(a) | b(a + 1) << 8


def script(at, first, last):
    """Follows the scripts from `at`. Returns the addresses that they use."""
    seen, todo, ends = set(), [at], []
    while todo:
        a = todo.pop()
        while a not in seen:
            if not first <= a < last:
                bad.append(f'script leaves its block at {a:04X}')
                return seen
            c = b(a)
            if c < 0x80:
                n = 3
            elif c == 0xE0:
                n = 2
                while b(a + n - 1) != 0xFF or n == 2:
                    n += 1
            elif c == 0xF7:
                bad.append(f'script has the unknown code F7 at {a:04X}')
                return seen
            else:
                n = 1 + ARGUMENTS.get(c, 0)
            seen.update(range(a, a + n))
            if c == 0xFD:
                todo.append(w(a + 1))
            a += n
            if c in (0xFC, 0xFF):
                break
        ends.append(a)
    return seen


def decode(i):
    at, n, kind = int(i['at'], 16), i['length'], i['kind']
    data = M[at - 0x4000:at - 0x4000 + n]
    if len(data) != n:
        return 'is past the end'
    if kind == 'bitmap' and i['width'] * i['height'] != n:
        return 'has another size than its picture'
    if kind == 'screen' and any(x & 0x80 for x in data[6144:]) and n == 6912:
        return None
    if kind == 'text' and not all(32 <= x < 127 or x == 255 for x in data):
        return 'has bytes that are no text'
    if kind == 'sizes':
        rows = [b(at + 3 * k) for k in range(i['count'])]
        if rows != sorted(rows, reverse=True):
            return 'does not fall with the distance'
    if kind == 'words' and any(not 0x4000 <= w(at + k) < 0xFF00 and w(at + k) for k in range(0, n - 1, 2)):
        return 'has a pointer out of memory'
    if kind == 'stages':
        for s in range(15):
            if not 0xCD00 <= w(at + 6 * s + 4) < 0xCE00:
                return f'has no backdrop for stage {s + 1}'
    if kind == 'extra' and any(b(at + 5 * k) not in (0xBC, 0xC2, 0xC8, 0xCE) for k in range(n // 5)):
        return 'has an unknown slot'
    if kind == 'backdrop':
        ends = data.count(0xFF)
        if ends < 4:
            return 'has too few ends'
    if kind == 'player' and n != 144 * i['count']:
        return 'has another size than its frames'
    if kind == 'script':
        used = script(int(i['entry'], 16), at, at + n)
        i['used'] = len(used)
    return None


items = json.load(open(os.path.join(HERE, 'map.json')))
covered = bytearray(65536)
for i in items:
    wrong = decode(i)
    if wrong:
        bad.append(f"{i['name']} {wrong}")
    for a in range(int(i['at'], 16), int(i['at'], 16) + i['length']):
        covered[a] = 1
size = os.path.getsize(os.path.join(os.path.dirname(os.path.dirname(HERE)), 'original', 'Space Harrier.tzx'))
print(f'the file: 0 to {tape.START - 1} are the loader, {tape.START} to {tape.START + tape.LENGTH - 1} the game, '
      f'{tape.START + tape.LENGTH} to {size - 1} the checksum')
start = None
for a in range(0x4000, 0xFF01):
    free = a < 0xFF00 and not covered[a]
    if free and start is None:
        start = a
    if not free and start is not None:
        print(f'in no item: {start:04X} to {a - 1:04X}, {a - start} bytes')
        start = None
for i in items:
    if 'used' in i:
        print(f"{i['name']}: {i['used']} of {i['length']} bytes are reached")
print(f'{len(items)} items, {len(bad)} errors')
for x in bad:
    print('  ' + x)
sys.exit(bool(bad))
