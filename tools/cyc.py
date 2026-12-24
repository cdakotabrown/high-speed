#!/usr/bin/env python3
"""Listing with processor cycles, for counting what a routine costs: tools/cyc.py <bank>:<from> <to>
Each run of instructions up to a branch, jump or label is one line: its cycles, then the instructions. A branch counts 2 (not
taken; taken 3, and 4 where (4!) stands: its target is on another page). (x) = an indexed read that takes a cycle more when it
leaves its page."""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import disasm as D
CYC = [7,6,2,8,3,3,5,5,3,2,2,2,4,4,6,6,2,5,2,8,4,4,6,6,2,4,2,7,4,4,7,7,6,6,2,8,3,3,5,5,4,2,2,2,4,4,6,6,2,5,2,8,4,4,6,6,2,4,2,7,4,4,7,7,
6,6,2,8,3,3,5,5,3,2,2,2,3,4,6,6,2,5,2,8,4,4,6,6,2,4,2,7,4,4,7,7,6,6,2,8,3,3,5,5,4,2,2,2,5,4,6,6,2,5,2,8,4,4,6,6,2,4,2,7,4,4,7,7,
2,6,2,6,3,3,3,3,2,2,2,2,4,4,4,4,2,6,2,6,4,4,4,4,2,5,2,5,5,5,5,5,2,6,2,6,3,3,3,3,2,2,2,2,4,4,4,4,2,5,2,5,4,4,4,4,2,4,2,4,4,4,4,4,
2,6,2,8,3,3,5,5,2,2,2,2,4,4,6,6,2,5,2,8,4,4,6,6,2,4,2,7,4,4,7,7,2,6,2,8,3,3,5,5,2,2,2,2,4,4,6,6,2,5,2,8,4,4,6,6,2,4,2,7,4,4,7,7]
d = D.load(); o = D.parse_loc(sys.argv[1]); e = (o & ~0x1FFF) + (int(sys.argv[2], 16) & 0x1FFF); line = []; total = 0; start = o
def fl():
    global line, total
    if line: print("%04X %3d  %s" % (D.to_addr(start), total, "; ".join(line)))
    line = []; total = 0
while o < e:
    if o not in d.ins: fl(); o += 1; continue
    n, m, v, k, s = d.ins[o]; op = d.prg[o]
    if o in d.labels: fl(); print("%s:" % d.labels[o])
    if not line: start = o
    c = CYC[op]; cross = (op & 0x1F) in (0x11, 0x19, 0x1C, 0x1D, 0x1E) and c < 5 + ((op & 0x1F) == 0x11)
    far = m == "rel" and ((D.to_addr(o) + 2) ^ (D.to_addr(o) + 2 + (d.prg[o + 1] ^ 0x80) - 0x80)) & 0xFF00
    line.append("%s %s%s" % (n, D.operand(d, o).replace("z:", "").replace("a:", ""), "(x)" if cross else "(4!)" if far else "")); total += c
    if m == "rel" or n in ("jmp", "rts", "rti", "jsr"): fl()
    o += k
fl()
