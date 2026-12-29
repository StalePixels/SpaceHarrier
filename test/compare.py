#!/usr/bin/env python3
"""compare.py OURS ORIGINAL STAGE: is every thing the same, in every pass?

OURS is state.txt of a run of fly.scn with STATE_EVERY=1. ORIGINAL is what
original.lua writes for the original in an emulator of a 48K Spectrum. In both,
nobody is at the keys. A thing is its type, distance, place, height and row.
Random numbers are not the same, so shots at the player (3A) and explosions (2A)
are left out."""
import re
import sys

THING = re.compile(r'\b([0-9a-f]{2}):z(\d+),x(\d+),h(\d+),r(\d+)')
SKIP = {0x20, 0x24, 0x28, 0x2A, 0x3A, 0x74, 0x46, 0x5A}


def things(line):
    return sorted(t for t in ((int(m[0], 16), *map(int, m[1:])) for m in THING.findall(line)) if t[0] not in SKIP)


stage = int(sys.argv[3])
ours, theirs = {}, []
for line in open(sys.argv[1]):
    m = re.search(r'passes (\d+) .* stage (\d+) ', line) or re.search(r' stage (\d+) .*score (\d{10}) ', line)
    if not m:
        continue
    n, at = (int(m[1]), int(m[2])) if 'passes' in line else (int(m[2]), int(m[1]))
    if at == stage and n < 100000:
        ours[n] = things(line)                      # the last sample of a pass
for line in open(sys.argv[2]):
    if f' stage {stage} ' in line:
        theirs.append(things(line))
ours = [ours[n] for n in sorted(ours)]
if stage == 1:
    ours = ours[next(i for i, t in enumerate(ours) if t):]
    theirs = theirs[next(i for i, t in enumerate(theirs) if t):]
else:                                               # after the jump, things of the old stage go
    for side in (ours, theirs):
        while side and side[0]:
            side.pop(0)
        while side and not side[0]:
            side.pop(0)
same = 0
for a, b in zip(ours, theirs):
    if a != b:
        print(f'stage {stage}, pass {same}: ours {[x for x in a if x not in b]}, the original {[x for x in b if x not in a]}')
        break
    same += 1
print(f'stage {stage}: {same} passes are the same, of {min(len(ours), len(theirs))}')
