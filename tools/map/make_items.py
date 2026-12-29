#!/usr/bin/env python3
"""Writes tools/map/map.json: every item of the original, by its address in
memory after the load. Run it after a change here."""
import json
import os

I = []


def item(name, at, length, kind, **more):
    I.append(dict(name=name, at=f'0x{at:04X}', length=length, kind=kind, **more))


item('loading/screen', 0x4000, 6912, 'screen')
item('workspace/printer', 0x5B00, 0x192, 'unused')
item('logo/harrier', 0x5C92, 21 * 23, 'bitmap', width=21, height=23)
item('font/letters', 0x5E80, 0x180, 'bitmap', width=1, height=0x180)
item('workspace/6000', 0x6000, 0x100, 'unused')
item('text/scores', 0x6100, 0x135, 'text')
item('workspace/6235', 0x6235, 11, 'unused')
item('script/first_stage', 0x6240, 1, 'bytes')
item('script/stages', 0x6241, 0x6AA1 - 0x6241, 'script', entry='0x6241')
item('loader/unscramble', 0x6AA1, 0x5F, 'code')
# 32x32 masters: a picture of 128 bytes, and an AND mask of
# 64 with a row for each two lines. Some share memory.
MASTERS = {
    'mine_open': (0x6B00, 0x6D68), 'mushroom': (0x6B78, 0x7E34), 'bush': (0x6BF0, 0x798C),
    'uriah': (0x6C68, 0x7EB4), 'jelly': (0x6CE8, 0x7E74),
    'armour_open': (0x6DE4, 0x6E64), 'armour': (0x6EA4, 0x6F24), 'ship_left': (0x6F64, 0x6FE4),
    'ship_right': (0x7024, 0x70A4), 'crab': (0x70E4, 0x7164), 'horned': (0x71A4, 0x73CC),
    'mine': (0x7260, 0x734C), 'pod': (0x72CC, 0x738C), 'bird_right': (0x742C, 0x74AC),
    'bird_left': (0x74EC, 0x756C), 'tree': (0x75AC, 0x7240), 'dragon_head': (0x766C, 0x772C),
    'stone_face': (0x778C, 0x780C), 'rock': (0x784C, 0x78CC), 'dragon_scale': (0x790C, 0x798C),
    'cloud_a': (0x79CC, 0xFE00), 'cloud_b': (0x7A34, 0xFE00), 'crystal': (0x7AB4, 0x7B34),
    'pillar': (0x7B74, 0x7240), 'trunk_a': (0x7BF4, 0x7C74), 'trunk_b': (0x7CB4, 0x7D34),
    'mammoth': (0x7D74, 0x7DF4), 'robot': (0x7EE4, 0x762C)}
for n, (p, m) in MASTERS.items():
    item('master/' + n, p, 128, 'bitmap', width=4, height=32)
    if m < 0xFE00:
        item('mask/' + n, m, 64, 'bitmap', width=4, height=16)
# Half pictures: 16 lines.
for n, p, m in (('dragon_neck', 0x76EC, 0x776C), ('uriah_joint', 0x6DA8, 0x7F58), ('horned_neck', 0x7224, 0x740C)):
    item('master/' + n, p, 64, 'bitmap', width=4, height=16)
    item('mask/' + n, m, 32, 'bitmap', width=4, height=8)
item('logo/elite_top', 0x7F78, 18, 'bitmap', width=6, height=3)
item('logo/elite', 0x7F8A, 108, 'bitmap', width=6, height=18)
item('text/copyright', 0x7FF6, 10, 'bytes')
item('code/start', 0x8000, 6, 'code')
item('table/floor_phases', 0x8006, 12, 'bytes')
item('table/floor_bands', 0x8012, 40, 'bytes')
item('workspace/803a', 0x803A, 0x32, 'unused')
item('table/sizes', 0x806C, 96, 'sizes', count=32)
item('table/shot_sizes', 0x80CC, 0x18, 'sizes', count=6)
item('table/masks', 0x80E4, 0x1C, 'bytes')
item('table/z_steps', 0x8100, 0x20, 'bytes')
item('table/draw', 0x8120, 0x56, 'words')
item('table/move', 0x8176, 0x56, 'words')
item('text/welcome', 0x81CC, 0x31, 'text')
item('workspace/81fd', 0x81FD, 3, 'unused')
item('table/stages', 0x8200, 0x60, 'stages')
item('table/attract', 0x825A, 0x1E, 'bytes')
item('table/circles', 0x8278, 0x73, 'bytes')
item('text/great', 0x82EB, 0x13, 'text')
item('workspace/82fe', 0x82FE, 2, 'unused')
item('table/extra_masters', 0x8300, 29 * 5, 'extra')
for a, b in ((0x8391, 3), (0x83E6, 0x14), (0x84DF, 0x9B), (0x85BA, 0x95), (0x865A, 0x1B3), (0x8975, 0x120),
             (0x8AA1, 0xD80), (0x9837, 0x303), (0x9B56, 0x5A), (0x9C4C, 13), (0x9C6E, 0x365), (0x9FD8, 0xEA),
             (0xA15D, 0x15E), (0xA355, 0x11E), (0xA483, 0x1FD), (0xA6D8, 0xED), (0xA7F9, 0x7D), (0xA8F8, 0x4F),
             (0xA960, 0x4AD), (0xAE12, 0x7AA), (0xB5CC, 0x62), (0xB631, 0xB), (0xB643, 0x265), (0xB8AD, 0x1E1)):
    item(f'code/{a:04x}', a, b, 'code')
item('loader/table', 0x8394, 82, 'unused')
item('code/unused_83fa', 0x83FA, 229, 'unused')
item('code/unused_857a', 0x857A, 64, 'code')
item('table/heights', 0x864F, 11, 'bytes')
item('code/draw_sizes', 0x880D, 360, 'code')
item('code/unused_8a95', 0x8A95, 12, 'unused')
item('code/unused_9821', 0x9821, 22, 'unused')
item('table/keys', 0x9B3A, 28, 'bytes')
item('text/menu', 0x9BB0, 156, 'text')
item('table/menu_colours', 0x9C59, 21, 'bytes')
item('text/name_end', 0x9FD3, 5, 'text')
item('text/attract', 0xA0C2, 155, 'text')
item('table/stage_masters', 0xA2BB, 154, 'words')
item('text/panel', 0xA473, 16, 'text')
item('code/unused_a680', 0xA680, 88, 'unused')
item('code/unused_a7c5', 0xA7C5, 52, 'unused')
item('text/stage_names', 0xA876, 130, 'text')
item('text/scrambled', 0xA947, 25, 'bytes')
item('code/unused_ae0d', 0xAE0D, 5, 'unused')
item('code/unused_b5bc', 0xB5BC, 16, 'unused')
item('table/checksum', 0xB62E, 3, 'bytes')
item('text/bonus', 0xB63C, 7, 'text')
item('code/raise', 0xB8A8, 5, 'code')
item('logo/space', 0xBA8E, 16 * 23, 'bitmap', width=16, height=23)
item('workspace/sizes', 0xBBFE, 0xC200 - 0xBBFE, 'unused')
item('backdrop/moved', 0xC200, 0xFF, 'bytes')
item('workspace/sizes_2', 0xC2FF, 0xCD72 - 0xC2FF, 'unused')
item('table/backdrops', 0xCD72, 103, 'backdrop')
item('backdrop/hills', 0xCDD9, 36, 'bitmap', width=4, height=9)
item('workspace/sizes_3', 0xCDFD, 0xD372 - 0xCDFD, 'unused')
item('backdrop/ruins', 0xD372, 126, 'bytes')
item('explosion/sizes', 0xD400, 0xD8B2 - 0xD400, 'bytes')
item('explosion/32', 0xD8B2, 192, 'bytes')
item('backdrop/rocks', 0xD972, 126, 'bytes')
item('shot/sizes', 0xDA00, 0xDEB7 - 0xDA00, 'bytes')
item('text/reversed', 0xDEB7, 0xDF60 - 0xDEB7, 'bytes')
item('player/fall', 0xDF60, 0x12 + 135 + 11, 'bytes')
item('table/side_steps', 0xE000, 0x20, 'bytes')
item('workspace/lists', 0xE020, 0x1E0, 'unused')
item('player/frames', 0xE200, 144 * 7, 'player', count=7)
item('workspace/objects', 0xE5F0, 0xEB00 - 0xE5F0, 'unused')
item('table/heights_on_screen', 0xEB00, 0x180, 'bytes')
item('floor/columns', 0xEC80, 0xF0F0 - 0xEC80, 'bytes')
item('workspace/end', 0xF0F0, 0xFF00 - 0xF0F0, 'unused')
I.sort(key=lambda i: int(i['at'], 16))
with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'map.json'), 'w') as f:
    f.write('[\n' + ',\n'.join(' ' + json.dumps(i) for i in I) + '\n]\n')
