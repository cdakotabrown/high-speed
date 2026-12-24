#!/usr/bin/env python3
"""Before a commit: number lists in the staged files that also stand in the ROM (6 or more in a row, 5 or more different). A person has to judge each: 01 02 04 08 is nobody's, a table is."""
import re, subprocess
rom = open('build/base.nes', 'rb').read()[16:]
N = r'-?(?:0x|\$)?[0-9A-Fa-f]{1,3}'
for f in subprocess.run(['git', 'ls-files', '--cached'], capture_output=True, text=True).stdout.split('\n'):
    if not f: continue
    t = open(f, errors='replace').read()
    for m in re.finditer(r'(?:' + N + r'\s*,\s*){5,}' + N, t):
        v = []
        for x in re.findall(r'-?(?:0x|\$)?[0-9A-Fa-f]+', m[0]):
            try: v.append((int(x.replace('0x', '').replace('$', ''), 16) if ('x' in x or '$' in x) else int(x)) & 255)
            except ValueError: v.append(0)
        b = bytes(v)
        best = max(((l, i) for i in range(len(b)) for l in range(6, len(b) - i + 1) if b[i:i + l] in rom and len(set(b[i:i + l])) > 4), default=None)
        if best: print(f, t[:m.start()].count('\n') + 1, 'of', len(b), ':', b[best[1]:best[1] + best[0]].hex(' '))
