#!/bin/sh
# Runs start.scn. PINESY_HARNESS is the folder of the pinesy harness.
: "${PINESY_HARNESS:?is not set: the folder of the pinesy harness}"
here=$(cd "$(dirname "$0")" && pwd)
GAME_NEX=${GAME_NEX:-$here/../build/release/SpaceHarrier.nex}
GAME_TAPE=${TMPDIR:-/tmp}/harrier-$$.tzx                # a path with no space
cp "$here/../original/Space Harrier.tzx" "$GAME_TAPE" || exit 1
trap 'rm -f "$GAME_TAPE"' EXIT
export GAME_NEX GAME_TAPE
"$PINESY_HARNESS/run.py" "$here/start.scn" || exit 1
runs=${PINESY_HARNESS_RUNS:?is not set: the folder for the runs}
"${PYTHON:-python3}" "$here/start.py" "$runs/start/latest"
