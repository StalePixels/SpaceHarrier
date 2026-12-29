#!/bin/sh
# tour.sh STAGE [STAGE ...]: starts a game, jumps to each stage in turn, and
# keeps the state and six snapshots of it. The player has 9 lives all the time.
here=$(cd "$(dirname "$0")" && pwd)
for stage in "$@"; do
    # the address of the F4 before each stage, from tools/map/check.py's script
    set -- 0 6241 62AE 63A4 6441 64A7 64B6 6525 6580 65EA 663C 664E 6690 66CE 6719 678D
    shift "$stage"
    sed "s/^seconds .*/seconds ${TOUR_SECONDS:-56}/; s/^snap .*/snap ${TOUR_SNAPS:-30 34 39 44 49 55}/" "$here/fly.scn" > "$here/tour$stage.scn"
    STATE_JUMP="26 $1 $((stage - 1))" STATE_POKE="lives 0 9; $TOUR_POKE" "$here/play.sh" "tour$stage" | grep -E '^exit'
    rm -f "$here/tour$stage.scn"
done
