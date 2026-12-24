#!/bin/sh
# like tools/ls.py, with addresses instead of the names of memory: for places where memory has a second use (the bonus stages)
cd "$(dirname "$0")/.." && for r in "$@"; do set -- $r; python3 tools/ls.py $1 $2; done | python3 -c '
import re, sys
m = {}
for l in open("build/gen/ram.h"):
    k = re.match(r"#define (\w+)\s+\(?&?ram\[0x([0-9A-F]+)\]", l)
    if k: m[k[1]] = int(k[2], 16)
def f(k): return "$%X" % (m[k[1]] + int(k[2] or 0)) if k[1] in m else k[0]
for l in sys.stdin:
    if not re.match(r"\S+:|  \.data", l): l = re.sub(r"\b([A-Z]\w+)(?:\+(\d+))?", f, l).replace("?", "")
    print(l, end="")'
