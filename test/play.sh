#!/bin/sh
# play.sh SCENARIO: runs a scenario of this folder, with the state in
# state.txt of its run. Needs PINESY_HARNESS and PINESY_HARNESS_RUNS.
: "${PINESY_HARNESS:?is not set: the folder of the pinesy harness}"
: "${PINESY_HARNESS_RUNS:?is not set: the folder for the runs}"
here=$(cd "$(dirname "$0")" && pwd)
GAME_NEX=${GAME_NEX:-$here/../build/release/SpaceHarrier.nex}
GAME_MAP=${GAME_MAP:-$(dirname "$GAME_NEX")/tmp/SpaceHarrier.map}
GAME_TAPE=${TMPDIR:-/tmp}/harrier-$$.tzx                # a path with no space
STATE_FILE=${TMPDIR:-/tmp}/harrier-$$.txt
PINESY_HARNESS_PROBE=$here/state.lua
export GAME_NEX GAME_MAP GAME_TAPE STATE_FILE PINESY_HARNESS_PROBE
cp "$here/../original/Space Harrier.tzx" "$GAME_TAPE" || exit 1
"$PINESY_HARNESS/run.py" "$here/$1.scn"; result=$?
mv "$STATE_FILE" "$PINESY_HARNESS_RUNS/$1/latest/state.txt"
mv "$STATE_FILE.script" "$PINESY_HARNESS_RUNS/$1/latest/script.txt"
rm -f "$GAME_TAPE"
exit $result
