"""adds up the seeds of tools/referee.sh; exit code 1 if anything differs, is missing, or was never compared"""
import re, sys
n = int(sys.argv[1]); tot = {}; order = []; bad = False; notes = {}; hand = 0
for s in range(1, n + 1):
    text = open(f'build/ref/calls{s}').read(); code = open(f'build/ref/exit{s}').read().strip(); rows = 0
    for l in text.splitlines():
        m = re.match(r'(\S.*?)\s+(PASS|FAIL|NODATA) calls (\d+) compared (\d+) \(changed something (\d+)\) failed (\d+) skipped (\d+)', l)
        if m:
            rows += 1
            if m[1] not in tot: tot[m[1]] = [0] * 5; order.append(m[1])
            for i in range(5): tot[m[1]][i] += int(m[i + 3])
        elif l.startswith('handed over'): hand += int(l.split()[2])
        else: notes.setdefault(l[:240], []).append(s)
    if not rows: print(f'seed {s} gave no result, exit code {code}'); bad = True
for l, s in list(notes.items())[:25]: print(l, '  seed', s[0])
print(f'{"routine":18}{"calls":>9}{"compared":>10}{"changed":>9}{"failed":>8}{"skipped":>8}')
for k in order:
    c, m, ch, f, sk = tot[k]; w = 'FAIL' if f else 'PASS' if m else 'NODATA'; bad |= w != 'PASS'
    print(f'{k:18}{c:9}{m:10}{ch:9}{f:8}{sk:8}  {w}')
seen = bytearray(131072)
for s in range(1, n + 1):
    try: d = open(f'build/ref/map{s}', 'rb').read()
    except FileNotFoundError: continue
    for i, x in enumerate(d): seen[i] |= x
open('build/ref/map', 'wb').write(seen)
print(f'{hand} frames compared up to the end of a ball, the pause menu or speech')
print(f'{n} seeds; the ROM ran {sum(1 for x in seen if x)} different instructions in calls that agreed')
sys.exit(bad)
