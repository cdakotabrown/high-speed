#!/bin/bash
# usage: tools/free.sh <frames> <seed> ...   free runs of the PC program next to the ROM from the power switch (pc/free.c), one process per seed; seeds from 1000 aim and play on.
#        WORK=1 tools/free.sh <frames> <seed>  also: where the time of the first piece of work goes that ends in another frame (WORK=2: of all longer work)
cd "$(dirname "$0")/.." && make -s build/pcfree || exit 1
mkdir -p build/ref; f=$1; shift; bad=0
# PROF="F:F9B2=ClearGameMemory:6,...": the names of C functions become addresses
if [ -n "$PROF" ]; then PROF=$(python3 - "$PROF" <<'PY'
import subprocess, sys
syms = {}
for l in subprocess.run(["nm", "build/pcfree"], capture_output=True, text=True).stdout.splitlines():
    p = l.split()
    if len(p) == 3 and p[1] in "tT": syms.setdefault(p[2], p[0])
out = []
for q in sys.argv[1].split(","):
    if "=" not in q: out.append(q); continue
    a, b = q.split("="); name, _, more = b.partition(":")
    if name not in syms: sys.stderr.write("no function %s\n" % name); continue
    out.append("%s=%s:%s" % (a, syms[name], more or "0"))
print(",".join(out))
PY
); export PROF; fi
for s in "$@"; do (timeout ${LIMIT:-55} build/pcfree $s $f > build/ref/free$s 2>&1; echo $? > build/ref/freeexit$s) & done; wait
for s in "$@"; do
  if [ -n "$WORK" ]; then python3 - build/ref/free$s <<'PY'
import re, subprocess, sys
t = open(sys.argv[1]).read(); a = sorted(set(re.findall(r"@(0x[0-9a-f]+)", t)))
if a:
    out = subprocess.run(["addr2line", "-e", "build/pcfree"] + a, capture_output=True, text=True).stdout.split("\n")
    m = {x: "/".join(o.split(" ")[0].split("/")[-2:]) for x, o in zip(a, out)}
    t = re.sub(r"@(0x[0-9a-f]+)", lambda x: m[x.group(1)], t)
print(t, end="")
PY
  else grep -v "^shift\|^  work\|^    " build/ref/free$s | cut -c1-600; fi
  r=$(cat build/ref/freeexit$s); [ "$r" = 0 ] || { bad=1; [ "$r" = 1 ] || echo "free seed $s: no result, exit $r"; }
done
[ $bad = 0 ] && echo "free: PASS" || echo "free: FAIL"
exit $bad
