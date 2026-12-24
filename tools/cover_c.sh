#!/bin/bash
# usage: tools/cover_c.sh <frames> <seed> ...   which lines of the C the twin's runs reach; the list goes to build/gcov/missed.txt
cd "$(dirname "$0")/.." && make -s build/twin || exit 1
f=$1; shift; rm -rf build/gcov; mkdir -p build/gcov; top=$PWD
(cd build/gcov && gcc -O0 --coverage -w -std=gnu11 -fwrapv -fno-strict-aliasing -I../gen -I../../c -o twin ../../c/*.c ../../c/tests/twin.c ../obj/nes_twin.o -Wl,--wrap=PlayMusic,--wrap=ChangeMusic) || exit 1
strip=$(echo "$top/build/gcov" | tr -cd / | wc -c)
for s in "$@"; do (GCOV_PREFIX=$top/build/gcov/p$s GCOV_PREFIX_STRIP=$strip timeout ${LIMIT:-58} build/gcov/twin $s $f > /dev/null; r=$?; [ $r = 0 ] || echo "seed $s: exit $r") & done; wait
python3 - "$@" <<'P'
import subprocess, glob, os, re, sys, shutil
os.chdir('build/gcov'); lines = hit = 0; out = open('missed.txt', 'w'); short = []
for c in sorted(glob.glob('../../c/*.c')):
    n = os.path.basename(c)[:-2]; seen = {}
    for s in sys.argv[1:]:
        g = f'p{s}/twin-{n}.gcda'
        if not os.path.exists(g): continue
        shutil.copy(g, f'twin-{n}.gcda')
        for l in subprocess.run(['gcov', '-t', '-o', '.', f'twin-{n}.gcda'], capture_output=True, text=True).stdout.split('\n'):
            m = re.match(r'\s*([-#=0-9*]+):\s*(\d+):(.*)', l)
            if m and m[1] != '-': e = seen.setdefault(int(m[2]), [False, m[3]]); e[0] |= m[1][0] not in '#='
    lines += len(seen); hit += sum(v[0] for v in seen.values()); miss = [(k, v[1]) for k, v in sorted(seen.items()) if not v[0]]
    if miss: short.append(f'{n} {len(miss)}'); print('==', n, len(miss), file=out); [print(k, t, file=out) for k, t in miss]
print(f'{hit} of {lines} lines reached; not reached: ' + ', '.join(short))
P
