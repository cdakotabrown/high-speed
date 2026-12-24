#!/bin/bash
# usage: tools/twin.sh <frames> <seed> ...   the whole game on the C alone next to the ROM, one process per seed. What the ROM ran goes to build/ref/twmap<seed>
cd "$(dirname "$0")/.." && make -s build/twin 2>&1 | grep -E "error|warning" ; mkdir -p build/ref; f=$1; shift; bad=0
for s in "$@"; do rm -f build/ref/twmap$s; (timeout ${LIMIT:-55} build/twin $s $f build/ref/twmap$s > build/ref/twin$s 2>&1; echo $? > build/ref/twexit$s) & done; wait
for s in "$@"; do r=$(cat build/ref/twexit$s)
  if [ "$r" = 0 ]; then cat build/ref/twin$s; elif [ "$r" = 4 ]; then echo "twin seed $s: 0 differ, ended early: $(tail -1 build/ref/twin$s)"; else bad=1; echo "twin seed $s: exit $r"; head -${L:-8} build/ref/twin$s | cut -c1-300; fi; done; exit $bad
