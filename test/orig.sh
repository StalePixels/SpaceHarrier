#!/bin/sh
# Is the memory that the program makes from the tape the same as that of
# tools/tape.py? It is read at the menu. Needs PINESY_HARNESS, SPECTRUM_ROM and
# PINESY_HARNESS_RUNS.
: "${PINESY_HARNESS:?is not set: the folder of the pinesy harness}"
: "${PINESY_HARNESS_RUNS:?is not set: the folder for the runs}"
: "${SPECTRUM_ROM:?is not set: the ROM of a 48K Spectrum}"
here=$(cd "$(dirname "$0")" && pwd)
GAME_NEX=${GAME_NEX:-$here/../build/release/SpaceHarrier.nex}
GAME_TAPE=${TMPDIR:-/tmp}/harrier-$$.tzx                # a path with no space
PINESY_HARNESS_PROBE=$here/ram.lua RAM_AT=22 RAM_PAGES="48 6"
RAM_FILE=${TMPDIR:-/tmp}/harrier-ram-$$.bin
export GAME_NEX GAME_TAPE PINESY_HARNESS_PROBE RAM_AT RAM_PAGES RAM_FILE
cp "$here/../original/Space Harrier.tzx" "$GAME_TAPE" || exit 1
trap 'rm -f "$GAME_TAPE" "$RAM_FILE" "$here/orig.scn"' EXIT
sed '/^key/d; /^snap/d; s/^seconds .*/seconds 24/' "$here/fly.scn" > "$here/orig.scn"
"$PINESY_HARNESS/run.py" "$here/orig.scn" || exit 1
"${PYTHON:-python3}" - "$here/../tools" "$RAM_FILE" <<'P'
import sys
sys.path.insert(0, sys.argv[1])
import tape
want = bytearray(tape.memory())
want[0xBF00:0xBFFF] = want[0x8200:0x82FF]
with open(sys.argv[2], 'rb') as f:
    got = f.read()
wrong = [a for a in range(0xBFFF) if got[a] != want[a]]
print(f'bytes of the original that differ: {len(wrong)}' + (f', first at {0x4000 + wrong[0]:04X}' if wrong else ''))
sys.exit(bool(wrong))
P
