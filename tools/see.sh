#!/bin/bash
# usage: tools/see.sh <seed> <frame> [from line] [to line]   writes to the picture unit and the mapper: ROM left, C right, with line.dot (program bank changes left out)
cd "$(dirname "$0")/.." && make -s build/pctest || exit 1
SEE=$2 build/pctest frame $1 $(($2+1)) > build/see$1.txt
side() { grep "^$1" build/see$2.txt | grep -v "8000=C[67]\|8001=0[0-7]\|2007" | awk -v a=$3 -v b=$4 '{split($2,q,"."); if (q[1]+0>=a && q[1]+0<=b) print}'; }
paste -d'|' <(side ROM $1 ${3:-0} ${4:-262}) <(side "C " $1 ${3:-0} ${4:-262})
