"""The one-bit pictures of the things on the tape, all as 32x32.

shapes(memory) gives {name: (ink, clear)}: lists of 1024 values, 1 where the
original has a set bit, and 1 where it shows what is behind. src/setup/shapes.c
does the same on the Next, with the same names in the same order (ORDER)."""
import json
import os

HERE = os.path.dirname(os.path.abspath(__file__))
MASTERS = ('mine', 'mine_open', 'mushroom', 'bush', 'tree', 'uriah', 'uriah_joint', 'jelly', 'armour_open',
           'armour', 'ship_left', 'ship_right', 'crab', 'horned', 'horned_neck', 'pod', 'bird_right', 'bird_left',
           'dragon_head', 'dragon_scale', 'dragon_neck', 'stone_face', 'rock', 'cloud_a', 'cloud_b', 'crystal',
           'pillar', 'trunk_a', 'trunk_b', 'mammoth', 'robot')
RUNNERS = tuple(f'player_{n}' for n in range(7))
ORDER = MASTERS + ('explosion', 'shot') + RUNNERS + ('player_fall',)


def bit(row, x):
    return row[x >> 3] >> (7 - (x & 7)) & 1


def pairs_9(data, pairs):
    """9 bytes for two lines of 24 pixels: from the right a pixel byte and its
    mask, three times, then the second line from the left."""
    ink, clear = [], []
    for r in range(pairs):
        q = data[9 * r:9 * r + 9]
        mask = q[5], q[3], q[1]
        ink += [(q[4], q[2], q[0]), (q[6], q[7], q[8])]
        clear += [mask, mask]
    return ink, clear


def pairs_12(data, pairs):
    """12 bytes for two lines of 32 pixels."""
    ink, clear = [], []
    for r in range(pairs):
        q = data[12 * r:12 * r + 12]
        mask = q[8], q[6], q[3], q[0]
        ink += [(q[9], q[7], q[4], q[1]), (q[10], q[11], q[5], q[2])]
        clear += [mask, mask]
    return ink, clear


def shapes(memory):
    items = {i['name']: i for i in json.load(open(os.path.join(HERE, 'map/map.json')))}

    def data(at, n):
        return memory[at - 0x4000:at - 0x4000 + n]

    found = {}
    for name in MASTERS:
        i = items['master/' + name]
        rows = data(int(i['at'], 16), i['length'])
        ink = [rows[4 * y:4 * y + 4] if 4 * y < len(rows) else bytes(4) for y in range(32)]
        k = items.get('mask/' + name)
        if k:
            rows = data(int(k['at'], 16), k['length'])
            clear = [rows[4 * (y >> 1):4 * (y >> 1) + 4] if 4 * (y >> 1) < len(rows) else b'\xff' * 4 for y in range(32)]
        else:
            clear = [b'\xff' * 4] * 32
        found[name] = [bit(r, x) for r in ink for x in range(32)], [bit(r, x) for r in clear for x in range(32)]
    ink, clear = pairs_12(data(0xD8B2, 192), 16)
    found['explosion'] = [bit(r, x) for r in ink for x in range(32)], [bit(r, x) for r in clear for x in range(32)]
    ink, clear = pairs_9(data(0xDDB6, 108), 12)          # 24x24, made larger
    found['shot'] = tuple([bit(rows[y * 3 >> 2], x * 3 >> 2) for y in range(32) for x in range(32)] for rows in (ink, clear))
    for n in range(7):                                      # 24 wide, in the middle
        ink, clear = pairs_9(data(0xE200 + 144 * n, 144), 16)
        found[f'player_{n}'] = tuple(
            [bit(rows[y], x - 4) if 4 <= x < 28 else fill for y in range(32) for x in range(32)]
            for rows, fill in ((ink, 0), (clear, 1)))
    ink, clear = pairs_9(data(0xDF72, 135), 15)
    ink, clear = ink + [bytes(3)] * 2, clear + [b'\xff' * 3] * 2
    found['player_fall'] = tuple(
        [bit(rows[y], x - 4) if 4 <= x < 28 else fill for y in range(32) for x in range(32)]
        for rows, fill in ((ink, 0), (clear, 1)))
    return {n: (i, [c & (1 - b) for c, b in zip(k, i)]) for n, (i, k) in found.items()}
