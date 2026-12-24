#!/usr/bin/env python3
"""Compact listing for reading: tools/ls.py <bank>:<from> <to>   (? = never seen running)"""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import disasm as D
d = D.load(); o = D.parse_loc(sys.argv[1]); e = (o & ~0x1FFF) + (int(sys.argv[2], 16) & 0x1FFF); raw = []; line = []
def fl():
    global raw, line
    if line: print("; ".join(line)); line = []
    if raw: print("  .data %04X %s" % (D.to_addr(raw[0]), " ".join("%02X" % d.prg[x] for x in raw[:64])) + (" ...(%d)" % len(raw) if len(raw) > 64 else "")); raw = []
while o < e:
    if o in d.ins:
        if raw: fl()
        n, m, v, k, s = d.ins[o]
        if o in d.labels:
            fl(); c = sorted({"%X:%04X" % (x >> 13, D.to_addr(x)) for x, t in d.xref.get(o, ()) if x is not None and t != "br"})
            print("%s%s:%s" % (d.labels[o], "" if d.labels[o].endswith("%04X" % D.to_addr(o)) else " %04X" % D.to_addr(o), "   <- " + " ".join(c[:6]) + ("+%d" % (len(c) - 6) if len(c) > 6 else "") if c else ""))
        line.append(("" if s else "?") + (n + " " + D.operand(d, o)).strip().replace("z:", "").replace("a:", ""))
        if len(line) >= 8 or m == "rel" or n in ("jmp", "rts", "rti", "jsr"): fl()
        if n in ("jmp", "rts", "rti"): print()
        o += k
    else: raw.append(o); o += 1
fl()
