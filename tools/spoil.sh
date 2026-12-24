#!/bin/bash
# Are the tests awake? Plants one mistake at a time in a copy of the C; each must be noticed. The list is tools/spoil.txt.
# Numbers under 40: single calls (referee). 40 to 69: whole games (twin), and what those miss, single calls. From 70: the console of the PC program (pctest).
cd "$(dirname "$0")/.." && make -s build/referee build/twin build/pctest || exit 1
export LIMIT=${LIMIT:-240}      # seconds for one run
rm -rf build/spoil; mkdir -p build/spoil
# The C as it is must pass the same calls, or "noticed" would mean nothing.
for s in 1 2 3 4 5 6 7 8; do (timeout $LIMIT build/referee calls $s 10000 8 > build/spoil/good$s 2>&1 || echo "THE GOOD C FAILS, seed $s: $(grep -m1 FAIL build/spoil/good$s | cut -c1-120)") & done > build/spoil/good; wait
[ -s build/spoil/good ] && { cat build/spoil/good; exit 1; }
one() { # number, file, sed expression
  d=build/spoil/$1; mkdir -p $d/pc $d/c; cp c/*.c c/game.h $d/c/; cp pc/*.c pc/*.h $d/pc/; t=$d/c/$2; o=c/$2; [ $1 -ge 70 ] && { t=$d/pc/$2; o=pc/$2; }
  sed -i "$3" $t; if cmp -s $o $t; then echo "$1 NOT PLANTED: $2 $3"; return; fi
  cc="gcc -std=gnu11 -O1 -w -fwrapv -fno-strict-aliasing -Ibuild/gen -I$d/c -I. -Ic/tests"
  if [ $1 -lt 40 ]; then $cc -o $d/run $d/c/*.c c/tests/referee.c build/obj/nes_emu.o -Wl,--wrap=PlaySpeech; seeds="1 2 3 4 5 6 7 8"
  elif [ $1 -lt 70 ]; then $cc -o $d/run $d/c/*.c c/tests/twin.c build/obj/nes_twin.o -Wl,--wrap=PlayMusic,--wrap=ChangeMusic; seeds="5 2 200 300 100 101 102 7 3 201 203 205 207 209"
    $cc -o $d/calls $d/c/*.c c/tests/referee.c build/obj/nes_emu.o -Wl,--wrap=PlaySpeech
  else ln -sfn "$PWD/tools" $d/tools; ln -sfn "$PWD/c/tests" $d/c/tests; $cc -o $d/run $d/c/*.c $d/pc/console.c $d/pc/apu.c $d/pc/test.c build/obj/nes_pc.o -lm -Wl,--wrap=hw_write; seeds="2 5 100"; fi || { echo "$1 DOES NOT COMPILE"; return; }
  for seed in $seeds; do
    if [ $1 -lt 40 ]; then timeout $LIMIT $d/run calls $seed 10000 8 > $d/log 2>&1; elif [ $1 -lt 70 ]; then timeout $LIMIT $d/run $seed 24000 > $d/log 2>&1; else timeout $LIMIT $d/run frame $seed 6000 > $d/log 2>&1; fi
    r=$?; [ $r = 4 ] && r=0; [ $r -ne 0 ] && break; done
  [ $r = 0 ] && [ $1 -ge 40 ] && [ $1 -lt 70 ] && for seed in 8 7 6 5 1 2 3 4; do timeout $LIMIT $d/calls calls $seed 10000 8 > $d/log 2>&1; r=$?; [ $r -ne 0 ] && { seed="$seed of the calls"; break; }; done
  [ $r = 124 ] && { echo "$1 TIMED OUT, proves nothing: $2 $3"; return; }
  [ $r -ne 0 ] && echo "$1 noticed by seed $seed: $2 $3  ($(grep -m1 -E 'FAIL|^frame|stopped' $d/log | cut -c1-90))" || echo "$1 MISSED: $2 $3"
}
export -f one
ONLY=${ONLY:-.}      # ONLY='^4' tools/spoil.sh: some of them
while IFS='|' read -r n f e; do [[ -n "$n" && $n =~ $ONLY ]] && printf '%s\0%s\0%s\0' "$n" "$f" "$e"; done < tools/spoil.txt | xargs -0 -n 3 -P ${JOBS:-6} bash -c 'one "$@"' _ | sort -n
