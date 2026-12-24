#!/usr/bin/env python3
"""Coverage over random play in tools/emu (not Mesen2): cfg/code_map.txt = runs of PRG offsets and flags, no ROM bytes.
  tools/cover.py [--seeds 24] [--frames 20000]      flags: 1 exec 2 read 4 jump target 8 subroutine; slot = where the bank was mapped"""
import argparse, os, random, sys
from multiprocessing import Pool
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
MAP = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "cfg/code_map.txt")
def play(a):
    seed, frames, pokes = a
    import nes
    from nes import N
    r = random.Random(seed); nes.power(); held = (); left = 0; stop = None
    style = seed % 4
    for f in range(frames):
        if left <= 0:
            left = r.randrange(2, 30); x = r.random()
            if seed == 0: held = ()
            elif style == 3: held = tuple(b for b in nes.BTN if r.random() < .25)
            elif x < .12: held = ("start",)
            elif x < .2: held = ("a",) ; left += 40
            else: held = tuple(b for b, p in (("a", .35), ("left", .35), ("b", .2), ("right", .15), ("down", .1), ("up", .1), ("select", .03)) if r.random() < p)
            if style == 1 and "start" in held and f > 3000 and r.random() < .9: held = ()
        left -= 1; nes.pad(*held)
        for ad, v, every in pokes:
            if f > 2500 and f % every == 0: N.ram[ad] = v
        e = nes.frame()
        if e: stop = "seed %d frame %d stop %d pc %s" % (seed, f, e, nes.addr(nes.lib.nes_prg_off(N.pc)) if N.pc >= 0x8000 else hex(N.pc)); break
    E = (nes.u32 * 48 * 0x20000).in_dll(nes.lib, "edge"); ed = set()
    for o in range(0x20000):
        if nes.cov[o] & 1 and nes.prg[o] in (0x20, 0x4C, 0x6C):
            t = nes.addr(o)
            for q in E[o]:
                if not q: break
                if nes.prg[o] == 0x6C or (q - 1) >> 14 != o >> 14: ed.add((o, q - 1))
    return bytes(nes.cov), bytes(nes.cov_slot), stop, ed
EDG = MAP.replace("code_map", "edges")
def read_edges():
    return {tuple(int(x, 16) for x in l.split()[:2]) for l in open(EDG) if l[0] != "#"} if os.path.exists(EDG) else set()
def write(cov, slot):
    out = ["# PRG offset, length, flags, slots (hex). Made by tools/cover.py; holds no byte of the ROM."]; i = 0
    while i < len(cov):
        j = i
        while j < len(cov) and (cov[j], slot[j]) == (cov[i], slot[i]): j += 1
        if cov[i]: out.append("%05X %X %X %X" % (i, j - i, cov[i], slot[i]))
        i = j
    open(MAP, "w").write("\n".join(out) + "\n")
def read():
    cov, slot = bytearray(0x20000), bytearray(0x20000)
    if os.path.exists(MAP):
        for l in open(MAP):
            if l[0] != "#":
                o, n, c, s = (int(x, 16) for x in l.split()); cov[o:o + n] = bytes([c]) * n; slot[o:o + n] = bytes([s]) * n
    return cov, slot
def main():
    ap = argparse.ArgumentParser(); ap.add_argument("--seeds", type=int, default=24); ap.add_argument("--first", type=int, default=0)
    ap.add_argument("--frames", type=int, default=20000); ap.add_argument("--poke", action="append", default=[], help="addr=value[/every], hex")
    a = ap.parse_args(); pk = []
    for p in a.poke:
        l, v = p.split("="); v, _, e = v.partition("/"); pk.append((int(l, 16), int(v, 16), int(e or "1")))
    cov, slot = read(); edges = read_edges(); before = sum(c & 1 for c in cov)
    with Pool(12) as p:
        for c, s, stop, ed in p.imap_unordered(play, [(k, a.frames, pk) for k in range(a.first, a.first + a.seeds)]):
            for i in range(len(cov)): cov[i] |= c[i]; slot[i] |= s[i]
            if stop: print(stop)
            edges |= ed
    open(EDG, 'w').write('# from, to (PRG offsets, hex): jumps through pointers and calls that leave their 16 KiB pair, as seen. Made by tools/cover.py\n' + ''.join('%05X %05X\n' % e for e in sorted(edges)))
    write(cov, slot); now = sum(c & 1 for c in cov); print("code bytes", now, "new", now - before, "read-only data", sum(c & 3 == 2 for c in cov))
    print("per bank", " ".join("%X:%d" % (b, sum(c & 1 for c in cov[b << 13:(b + 1) << 13])) for b in range(16)))
    print("slots", {b: sorted({s for s in slot[b << 13:(b + 1) << 13] if s}) for b in range(16)})
if __name__ == "__main__": main()
