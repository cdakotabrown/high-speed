#!/bin/bash
# usage: tools/pcwork.sh <frames> <seed> ...   compares each frame of the PC program with the ROM, and how long loading and speech take on both sides
cd "$(dirname "$0")/.." && make -s build/pctest || exit 1
mkdir -p build/ref; f=$1; shift; bad=0
for s in "$@"; do (WORK=1 timeout ${LIMIT:-55} build/pctest frame $s $f > build/ref/pc$s 2>&1; echo $? > build/ref/pcexit$s) & done; wait
for s in "$@"; do grep "^frame seed" build/ref/pc$s || { echo "pc seed $s: no result, exit $(cat build/ref/pcexit$s)"; tail -1 build/ref/pc$s; bad=1; }; done
for s in "$@"; do grep "^work" build/ref/pc$s; done | awk '{k=$4" "$5; n[k]+=$6; r[k]+=$10; c[k]+=$12} END {for (k in n) printf "work from state %s %d times, frames on average: ROM %.1f, PC %.1f\n", k, n[k], r[k]/n[k], c[k]/n[k]}' | sort
for s in "$@"; do [ "$(cat build/ref/pcexit$s)" = 0 ] || { bad=1; grep "state [0-9A-F]* ->\|stopped\|does not" build/ref/pc$s | head -4; }; done
exit $bad
