#!/usr/bin/env python3
"""Which instructions of the ROM have been compared with the C? "ran" = the referee's calls that agreed (build/ref/map) and the twin's games
without a difference (build/ref/twmap*). Known instructions are those of the disassembly. What is listed was never compared.
Usage: tools/uncovered.py [-v]"""
import glob, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import disasm as D
d = D.load(); seen = bytearray(open(D.ROOT + '/build/ref/map', 'rb').read()) if os.path.exists(D.ROOT + '/build/ref/map') else bytearray(131072); one = sum(1 for o in d.ins if seen[o])
for f in glob.glob(D.ROOT + '/build/ref/twmap*'):
    for i, x in enumerate(open(f, 'rb').read()): seen[i] |= x
miss = sorted(o for o in d.ins if not seen[o]); runs = []; strange = [o for o in range(131072) if seen[o] and o not in d.ins]
for o in miss:
    if runs and o - runs[-1][1] < 4: runs[-1][1] = o + d.ins[o][3]; runs[-1][2] += 1
    else: runs.append([o, o + d.ins[o][3], 1])
print(f'{len(d.ins)} instructions known; {one} ran in calls that agreed, {len(d.ins) - len(miss)} there or in whole games that agreed, {len(miss)} never; {len(strange)} ran that the disassembly does not know')
for a, b, n in runs: print(' %X:%04X-%04X(%d)' % (a >> 13, D.to_addr(a), D.to_addr(a) + b - a, n), end='' if '-v' not in sys.argv else '\n')
print()
