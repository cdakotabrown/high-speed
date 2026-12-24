#!/usr/bin/env python3
"""Are the pictures of tools/emu those of Mesen2? Same buttons, a picture every STEP frames, every pixel. Colours are compared as
"the same colour number always gives the same colour", since each program has its own palette. The pictures of pc/ are compared with tools/emu
(build/pctest).  tools/check_picture.py [--seeds 4] [--frames 6000] [--step 97]"""
import argparse, collections, os, sys
from concurrent.futures import ProcessPoolExecutor
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import check_core as K, shots
LUA = """
emu.addEventCallback(function() n = (n or 0) + 1; if n % PIC == 0 then
  local s, t = emu.takeScreenshot(), {} for k = 1, #s do t[k] = HX[s:byte(k)] end
  print("PIC " .. n .. " " .. table.concat(t)) end end, emu.eventType.endFrame)
"""
def one(a):
    seed, frames, step, back = a; ev = K.pads(seed, frames)
    out = K.mesen('PADS="%s"\nSTEP=100000\nPIC=%d\nFRAMES=%d\n' % (",".join("%d:%X" % e for e in ev), step, frames) + open(K.R + "/tools/lua/ram_log.lua").read() + LUA)
    pic = {}; p = K.R + "/build/pic%d.png" % seed
    for l in out.splitlines():
        if l.startswith("PIC "):
            _, f, h = l.split(); open(p, "wb").write(bytes.fromhex(h)); pic[int(f)] = shots.read_rgb_png(p)
    import nes; nes.power(); nes.render(); at = dict(ev); pairs = []; votes = {}
    for fr in range(1, frames + 1):
        if fr - 1 in at: nes.N.pad[0] = at[fr - 1]
        if nes.frame(): return seed, "tools/emu stopped"
        if fr + back in pic:
            w, h, rows = pic[fr + back]; m = b"".join(rows); s = bytes(nes.nes_screen); top = (240 - h) // 2; pairs.append((fr, s[top * 256:(top + h) * 256], m))
            for i, c in enumerate(pairs[-1][1]): votes.setdefault(c, collections.Counter())[m[3 * i:3 * i + 3]] += 1
    pal = {c: v.most_common(1)[0][0] for c, v in votes.items()}; bad = []
    for fr, s, m in pairs:
        d = [i for i, c in enumerate(s) if m[3 * i:3 * i + 3] != pal[c]]
        if d: bad.append("%d: %d pixels, lines %d-%d" % (fr, len(d), d[0] >> 8, d[-1] >> 8))
    return seed, "%d pictures, %d the same, %d colours; others: %s" % (len(pairs), len(pairs) - len(bad), len(pal), bad)
if __name__ == "__main__":
    ap = argparse.ArgumentParser(); ap.add_argument("--seeds", type=int, default=4); ap.add_argument("--frames", type=int, default=6000); ap.add_argument("--step", type=int, default=97); ap.add_argument("--back", type=int, default=1, help="takeScreenshot at the end of a frame gives the picture of that many frames before"); a = ap.parse_args()
    with ProcessPoolExecutor(4) as p:
        for s, t in p.map(one, [(s, a.frames, a.step, a.back) for s in range(1, a.seeds + 1)]): print("seed %d: %s" % (s, t))
