#!/bin/sh
# boss.sh STAGE:ADDRESS ...: as tour.sh, and 81 passes later the script jumps to
# the address, that of a boss.
here=$(cd "$(dirname "$0")" && pwd)
for x in "$@"; do
    STATE_THEN="81 ${x#*:}" "$here/tour.sh" "${x%:*}"
    rm -rf "$PINESY_HARNESS_RUNS/boss${x%:*}"
    mv "$PINESY_HARNESS_RUNS/tour${x%:*}" "$PINESY_HARNESS_RUNS/boss${x%:*}"
done
