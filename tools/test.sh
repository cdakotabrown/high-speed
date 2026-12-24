#!/bin/bash
# All comparisons of the C with the ROM; writes docs/coverage.md. Exit code 1 if anything failed, is missing or was never compared.
#   calls   single routines and whole frames, from states of real play and altered ones     (c/tests/referee.c calls)
#   hybrid  the ROM plays, the C answers in its place                                        (referee.c hybrid)
#   twin    whole games on the C alone next to the ROM, sound included                       (c/tests/twin.c)
#   pc      each frame of the PC program: memory, picture unit, every pixel                  (pc/test.c)
cd "$(dirname "$0")/.." || exit 1
make -s build/referee build/twin build/pctest || exit 1
bad=0; r=build/ref; mkdir -p $r docs; rm -f $r/twmap*
tools/referee.sh 8 10000 8 > $r/report 2>&1 & a=$!
for s in 1 2 3 4 5 6 7 8; do (T=PlayFrame timeout 170 build/referee hybrid $s 14000 > $r/hybrid$s 2>&1; echo $? > $r/hexit$s) & done
wait $a || bad=1; wait
for s in 1 2 3 4 5 6 7 8; do [ "$(cat $r/hexit$s)" = 0 ] || bad=1; done
LIMIT=150 tools/twin.sh 24000 $(seq 1 12) $(seq 100 107) > $r/twins1 2>&1 || bad=1
LIMIT=150 tools/twin.sh 24000 $(seq 108 115) $(seq 200 211) $(seq 300 307) > $r/twins2 2>&1 || bad=1
LIMIT=150 tools/pcwork.sh 9000 $(seq 1 12) $(seq 100 107) > $r/pcs 2>&1 || bad=1
{ echo "# What the C was compared with"; echo "Made by \`make test\` on $(date +%F). \"altered\" states included; \"changed\" = the call changed memory at all."
  echo; echo "## Instructions of the ROM that ran in comparisons without a difference"; echo '```'; python3 tools/uncovered.py; echo '```'
  echo; echo "## Whole games on the C alone"; echo '```'; cat $r/twins1 $r/twins2; echo '```'
  echo; echo "## Frames of the PC program"; echo '```'; cat $r/pcs; echo '```'
  echo; echo "## Single calls"; echo '```'; grep -v "skipped [A-Z]" $r/report; echo
  for s in 1 2 3 4 5 6 7 8; do grep "^hybrid" $r/hybrid$s || echo "hybrid seed $s: NO RESULT"; done; echo '```'
  echo; echo "Skipped, the first of each seed and routine:"; echo '```'; grep "skipped [A-Z]" $r/report | sed 's/;.*//' | sort | uniq -c; echo '```'; } > docs/coverage.md
cat docs/coverage.md; [ $bad = 0 ] && echo "test: PASS" || echo "test: FAIL"; exit $bad
