#!/bin/sh
# beat.sh STAGE:ADDRESS:TYPES ...: goes to a boss as boss.sh does, and beats it.
# The player is always before a thing of the types (hexadecimal, with _ between
# them), fires all the time, and has 9 lives. It passes when the next stage starts,
# or the menu after stage 15.
here=$(cd "$(dirname "$0")" && pwd)
python=${PYTHON:-python3}
failed=0
for x in "$@"; do
    stage=${x%%:*} rest=${x#*:}
    sed 's/^keytiming.*/keytiming 0.1 0.1 0.1/' "$here/fly.scn" > "$here/beat$stage.fly"
    "$python" -c "for i in range(4 * ${BEAT_SECONDS:-120}): print(f'key {30 + i * .25} m')" >> "$here/beat$stage.fly"
    set -- 0 6241 62AE 63A4 6441 64A7 64B6 6525 6580 65EA 663C 664E 6690 66CE 6719 678D
    shift "$stage"
    sed "s/^seconds .*/seconds ${BEAT_SECONDS:-120}/; s/^snap .*/snap 40 50 60 75 90 115/" "$here/beat$stage.fly" > "$here/beat$stage.scn"
    rm "$here/beat$stage.fly"
    STATE_AIM=$(echo "${rest#*:}" | tr _ ' ') STATE_JUMP="26 $1 $((stage - 1))" STATE_THEN="81 ${rest%:*}" \
        STATE_POKE="lives 0 9" "$here/play.sh" "beat$stage" > /dev/null
    rm "$here/beat$stage.scn"
    # after stage 15 comes the menu, with stage 1
    if sed -n "/ stage $stage /,\$p" "$PINESY_HARNESS_RUNS/beat$stage/latest/state.txt" |
        grep -q " stage $((stage % 15 + 1)) "; then
        echo "stage $stage: the boss is beaten, and stage $((stage % 15 + 1)) starts"
    else
        echo "stage $stage: the boss is not beaten"
        failed=1
    fi
done
exit $failed
