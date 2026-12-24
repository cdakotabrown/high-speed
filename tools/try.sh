#!/bin/sh
# usage: tools/try.sh <frames> <altered states> [routine]   (S=4: seeds 5 to 8, which go through the bonus stages)   a quick look: four seeds at a time, only what fails, and the sums
cd "$(dirname "$0")/.." && make build/referee 2>&1 | grep -E "error|warning|undefined" | head -20
rm -f build/ref/try*
for s in 1 2 3 4; do (T="$3" ; [ -n "$T" ] && export T || unset T; timeout 50 build/referee ${MODE:-calls} $((s + ${S:-0})) $1 $2 > build/ref/try$s 2>&1; echo "exit $?" >> build/ref/try$s) & done; wait
grep -h "FAIL.*(\|did not come back from\|draws its\|did not come back; *$" build/ref/try* | grep -v "^[A-Z]" | cut -c1-${W:-330} | head -${L:-12}
cat build/ref/try* | grep -E "^[A-Za-z].* calls [0-9]" | awk '{k=$0; sub(/ (PASS|FAIL|NODATA) calls.*/,"",k); sub(/ +$/,"",k); match($0,/compared [0-9]+/); c[k]+=substr($0,RSTART+9,RLENGTH-9); match($0,/failed [0-9]+/); f[k]+=substr($0,RSTART+7,RLENGTH-7); match($0,/skipped [0-9]+/); s[k]+=substr($0,RSTART+8,RLENGTH-8)} END {for (k in c) if (f[k]) printf "FAIL %s %d of %d\n",k,f[k],c[k]; else if (!c[k]) n=n" "k; else p++; printf "%d pass; no data:%s\n",p,n}'
grep -h "^exit\|^hybrid\|stopped" build/ref/try* | sort | uniq -c
