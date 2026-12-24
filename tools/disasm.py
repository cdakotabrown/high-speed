#!/usr/bin/env python3
"""Coverage-driven 6502 disassembler: build/base.nes + cfg/ -> src/bankXX.s, src/labels.inc, src/ram.inc, src/nes.cfg.
Bytes that ran are decoded; code reached from them by branch/jmp/jsr that never ran is decoded and marked '?'. The rest is .incbin.
As a library: load() returns a Dis with .ins {offset: (op, mode, operand, size, seen)}, .labels, .xref. Usage: tools/disasm.py"""
import glob, os, re, sys
from collections import defaultdict
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import cover
ROOT = cover.MAP.rsplit("/cfg/", 1)[0]
OPS = {}
def grp(n, s):
    for t in s.split(): o, m = t.split(":"); OPS[int(o, 16)] = (n, m)
for b, n in ((0, "ora"), (0x20, "and"), (0x40, "eor"), (0x60, "adc"), (0x80, "sta"), (0xA0, "lda"), (0xC0, "cmp"), (0xE0, "sbc")):
    for o, m in ((1, "ix"), (5, "z"), (9, "i"), (13, "a"), (17, "iy"), (21, "zx"), (25, "ay"), (29, "ax")):
        if (b, o) != (0x80, 9): OPS[b + o] = (n, m)
for b, n in ((0, "asl"), (0x20, "rol"), (0x40, "lsr"), (0x60, "ror"), (0xC0, "dec"), (0xE0, "inc")):
    for o, m in ((6, "z"), (14, "a"), (22, "zx"), (30, "ax")): OPS[b + o] = (n, m)
    if b < 0x80: OPS[b + 10] = (n, "acc")
grp("stx", "86:z 8E:a 96:zy"); grp("sty", "84:z 8C:a 94:zx"); grp("ldx", "A2:i A6:z AE:a B6:zy BE:ay"); grp("ldy", "A0:i A4:z AC:a B4:zx BC:ax")
grp("cpx", "E0:i E4:z EC:a"); grp("cpy", "C0:i C4:z CC:a"); grp("bit", "24:z 2C:a"); grp("jmp", "4C:a 6C:ind"); grp("jsr", "20:a")
for t in "10bpl 30bmi 50bvc 70bvs 90bcc B0bcs D0bne F0beq".split(): OPS[int(t[:2], 16)] = (t[2:], "rel")
for t in "00brk 08php 18clc 28plp 38sec 40rti 48pha 58cli 60rts 68pla 78sei 88dey 8Atxa 98tya 9Atxs A8tay AAtax B8clv BAtsx C8iny CAdex D8cld E8inx EAnop F8sed".split(): OPS[int(t[:2], 16)] = (t[2:], "imp")
LEN = dict(imp=0, acc=0, i=1, z=1, zx=1, zy=1, ix=1, iy=1, rel=1, a=2, ax=2, ay=2, ind=2)
FMT = dict(imp="", acc="a", i="#%s", z="z:%s", zx="z:%s,x", zy="z:%s,y", ix="(%s,x)", iy="(%s),y", rel="%s", a="a:%s", ax="a:%s,x", ay="a:%s,y", ind="(%s)")
HW = {0x2000 + i: n for i, n in enumerate("PPUCTRL PPUMASK PPUSTATUS OAMADDR OAMDATA PPUSCROLL PPUADDR PPUDATA".split())}
HW.update({0x4000 + i: n for i, n in enumerate("SQ1_VOL SQ1_SWEEP SQ1_LO SQ1_HI SQ2_VOL SQ2_SWEEP SQ2_LO SQ2_HI TRI_LINEAR APU_4009 TRI_LO TRI_HI NOISE_VOL APU_400D NOISE_LO NOISE_HI DMC_FREQ DMC_RAW DMC_START DMC_LEN OAMDMA SND_CHN JOY1 JOY2".split())})
MMC = {0x8000: "MMC3_SELECT", 0x8001: "MMC3_DATA", 0xA000: "MMC3_MIRROR", 0xA001: "MMC3_RAM", 0xC000: "MMC3_IRQLATCH", 0xC001: "MMC3_IRQRELOAD", 0xE000: "MMC3_IRQOFF", 0xE001: "MMC3_IRQON"}
def base(b): return 0x8000 if b == 14 else 0xE000 if b == 15 else 0xA000 + (b & 1) * 0x2000   # MMC3 PRG mode 1, see docs/ROM.md
def to_addr(o): return base(o >> 13) + (o & 0x1FFF)
def to_off(a, frm):
    """PRG offset of CPU address a as seen from code at offset frm; None if the bank is not known from there"""
    if a >= 0xE000: return (15 << 13) + (a - 0xE000)
    if 0x8000 <= a < 0xA000: return (14 << 13) + (a - 0x8000)
    if a < 0x8000 or frm >> 13 >= 14: return None
    return ((frm >> 14) << 14) + (a - 0xA000)
def cfg_lines(kind):
    for p in ["cfg/%s.txt" % kind] + sorted(glob.glob(ROOT + "/cfg/%s.d/*.txt" % kind)):
        p = os.path.join(ROOT, p)
        if os.path.exists(p):
            for l in open(p):
                c = l.partition(";")[2].strip(); l = l.split(";")[0].split("#")[0].split()
                if l: yield l, c
def parse_loc(s): b, a = s.split(":"); return (int(b, 16) << 13) + (int(a, 16) & 0x1FFF)
class Dis: pass
def load():
    d = Dis(); rom = open(ROOT + "/build/base.nes", "rb").read(); d.header, d.prg = rom[:16], rom[16:16 + 0x20000]
    d.cov, d.slot = cover.read(); d.ins, d.xref = {}, defaultdict(set)
    d.calls = {parse_loc(l[0]): parse_loc(l[1]) for l, _ in cfg_lines("calls")}   # call site in a fixed bank -> where it goes
    entries = [parse_loc(l[0]) for l, _ in cfg_lines("entries")]; d.dyn = defaultdict(set)
    for a, b in cover.read_edges():
        if d.prg[a] == 0x6C: entries.append(b); d.dyn[a].add(b)
        elif d.prg[a] in (0x20, 0x4C):
            v = d.prg[a + 1] | d.prg[a + 2] << 8
            if v == to_addr(b): d.dyn[a].add(b)
    for a, t in d.dyn.items():
        if d.prg[a] != 0x6C and len(t) == 1: d.calls.setdefault(a, next(iter(t)))
    d.inline = {parse_loc(l[0]): int(l[1], 16) for l, _ in cfg_lines("inline")}     # routines followed by n data bytes
    owner = {}
    def put(o, seen):
        op = d.prg[o]
        if op not in OPS: return None
        n, m = OPS[op]; k = 1 + LEN[m]
        if any(q in owner for q in range(o, o + k)) or (o & 0x1FFF) + k > 0x2000: return None
        v = int.from_bytes(d.prg[o + 1:o + k], "little"); d.ins[o] = (n, m, v, k, seen)
        for q in range(o, o + k): owner[q] = o
        return d.ins[o]
    i = 0; work = []
    while i < 0x20000:                       # executed bytes: consecutive, instruction by instruction
        if d.cov[i] & 1:
            r = put(i, True)
            if r: work.append(i); i += r[3]; continue
            print("cannot decode executed byte %X:%04X" % (i >> 13, to_addr(i)), file=sys.stderr)
        i += 1
    for e in entries:
        if e not in d.ins and put(e, False): work.append(e)
        d.xref[e].add((None, "entry"))
    while work:
        o = work.pop(); n, m, v, k, _ = d.ins[o]; nxt = []
        if m == "rel": t = o + 2 + (v - 256 if v > 127 else v); nxt = [t, o + 2]; d.xref[t].add((o, "br"))
        elif n in ("jmp", "jsr") and m == "a":
            t = d.calls.get(o, to_off(v, o))
            if t is not None: nxt = [t]; d.xref[t].add((o, n))
            if n == "jsr" and t not in d.inline: nxt.append(o + k)
        elif n in ("rts", "rti", "brk") or n == "jmp": pass
        else: nxt = [o + k]
        for t in nxt:
            if 0 <= t < 0x20000 and t not in owner:
                if put(t, False): work.append(t)
    d.labels = {}; d.notes = {}
    for l, c in cfg_lines("labels"):
        o = parse_loc(l[0]); d.labels[o] = l[1]
        if c: d.notes[o] = c
    for t in d.xref:
        if t in d.ins: d.labels.setdefault(t, "b%X_%04X" % (t >> 13, to_addr(t)))
    d.ram = []; d.ramnotes = {}
    for l, c in cfg_lines("ram"): d.ram.append((int(l[0], 16), int(l[1], 16), l[2])); d.ramnotes[int(l[0], 16)] = c
    d.owner = owner; return d
def ram_name(d, a):
    for s, n, w in d.ram:
        if s <= a < s + n: return w if a == s else "%s+%d" % (w, a - s)
def operand(d, o):
    n, m, v, k, _ = d.ins[o]
    if m in ("imp", "acc"): return FMT[m]
    if m == "rel": s = d.labels[o + 2 + (v - 256 if v > 127 else v)] if (o + 2 + (v - 256 if v > 127 else v)) in d.ins and (o + 2 + (v - 256 if v > 127 else v)) >> 13 == o >> 13 else "*%+d" % (2 + (v - 256 if v > 127 else v))
    elif m == "i": s = "$%02X" % v
    elif v < 0x800: s = ram_name(d, v) or ("$%02X" if k == 2 else "$%04X") % v
    elif v in HW: s = HW[v]
    elif v in MMC and n in ("sta", "stx", "sty") and m == "a": s = MMC[v]
    else:
        t = d.calls.get(o, to_off(v, o)); s = "$%04X" % v
        if t is not None and t in d.labels and (t in d.ins or t not in d.owner): s = d.labels[t]
    if n in ("jmp", "jsr") and m == "a": return s
    return FMT[m] % s
def main():
    os.chdir(ROOT); d = load(); os.makedirs("src", exist_ok=True); lab = set(); total = seen = 0
    for b in range(16):
        out = ["; generated by tools/disasm.py from the player's ROM: do not edit, names go into cfg/", '.setcpu "6502"', '.include "nes.inc"', '.include "ram.inc"', '.include "labels.inc"', '.segment "BANK%02X"' % b, ""]
        o, end = b << 13, (b + 1) << 13; raw = None
        def flush(e):
            if raw is not None: out.append('    .incbin "build/base.nes", $%05X, $%X' % (raw + 16, e - raw))
        while o < end:
            if o in d.labels and (o in d.ins or o not in d.owner):
                flush(o); raw = None
                c = sorted("%X:%04X" % (x >> 13, to_addr(x)) for x, k in d.xref.get(o, ()) if x is not None and k != "br")
                if c: out.append("")
                if o in d.notes: out.append("; " + d.notes[o])
                if c: out.append("; called from " + " ".join(c[:8]) + (" ..." if len(c) > 8 else ""))
                out.append(d.labels[o] + ":"); lab.add(o)
            if o in d.ins:
                flush(o); raw = None; n, m, v, k, s = d.ins[o]; total += 1; seen += s
                if o in d.dyn and (n, m) == ("jmp", "ind"): out.append("; goes to " + " ".join(d.labels[t] for t in sorted(d.dyn[o])))
                out.append("%-44s;%s %04X" % ("    %s %s" % (n, operand(d, o)), " " if s else "?", to_addr(o))); o += k
                if n in ("rts", "rti", "jmp"): out.append("")
            else:
                if raw is None: raw = o
                o += 1
        flush(end); open("src/bank%02X.s" % b, "w").write("\n".join(out) + "\n")
    with open("src/labels.inc", "w") as f:
        for o, n in sorted(d.labels.items()): f.write((".global %s\n" % n) if o in lab else "%s = $%04X\n" % (n, to_addr(o)))
    with open("src/ram.inc", "w") as f:
        for s, n, w in d.ram: f.write("%s = $%04X\n" % (w, s))
    os.makedirs("build/gen", exist_ok=True)
    with open("build/gen/ram.h", "w") as f:                            # the same names for the C
        f.write("/* generated by tools/disasm.py from cfg/ram.d: do not edit */\n")
        for s, n, w in d.ram: f.write(("#define %-14s ram[0x%03X]" % (w, s) if n == 1 else "#define %-14s (&ram[0x%03X])" % (w, s)) + ("   /* %s */" % d.ramnotes[s].replace("/*", "").replace("*/", "") if d.ramnotes[s] else "") + "\n")
    with open("src/nes.inc", "w") as f:
        for a, n in {**HW, **MMC}.items(): f.write("%s = $%04X\n" % (n, a))
    with open("src/header.s", "w") as f: f.write('.segment "HEADER"\n    .byte ' + ",".join("$%02X" % x for x in d.header) + '\n.segment "CHR"\n    .incbin "build/base.nes", $20010, $10000\n')
    with open("src/nes.cfg", "w") as f:
        f.write("MEMORY {\n  HEADER: start=0, size=$10, file=%O;\n" + "".join("  BANK%02X: start=$%04X, size=$2000, file=%%O;\n" % (b, base(b)) for b in range(16)) + "  CHR: start=0, size=$10000, file=%O;\n}\nSEGMENTS {\n" + "".join("  %s: load=%s, type=ro;\n" % (s, s) for s in ["HEADER"] + ["BANK%02X" % b for b in range(16)] + ["CHR"]) + "}\n")
    print("%d instructions, %d of them seen running, %d labels" % (total, seen, len(d.labels)))
if __name__ == "__main__": main()
