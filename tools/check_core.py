#!/usr/bin/env python3
"""Is tools/emu a trustworthy referee? Plays the same buttons in Mesen2 and in tools/emu and compares RAM (stack page left out:
dead bytes below the stack pointer) every STEP frames.  tools/check_core.py [--seeds 4] [--frames 9000] [--step 5]"""
import argparse, os, random, subprocess, sys, tempfile
from concurrent.futures import ProcessPoolExecutor
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
START = 1620    # frame of the second START button: from here on it is a game
def pads(seed, frames):
    r = random.Random(seed * 7919); f = 1500; ev = [(1500, 8), (1505, 0), (1620, 8), (1625, 0)]; f = 1900
    while f < frames:
        x = r.random(); v = 0
        if x < .15: v = 1; n = r.randrange(40, 130)
        else:
            for bit, p in ((1, .4), (64, .4), (2, .15), (128, .1), (32, .1), (16, .05)): v |= bit if r.random() < p else 0
            n = r.randrange(2, 25)
        ev.append((f, v)); f += n
    return ev
def one(a):
    seed, frames, step = a; ev = pads(seed, frames)
    src = 'PADS="%s"\nSTEP=%d\nFRAMES=%d\n' % (",".join("%d:%X" % e for e in ev), step, frames) + open(R + "/tools/lua/ram_log.lua").read()
    import hashlib; os.makedirs(R + "/build/mesenlog", exist_ok=True)
    key = R + "/build/mesenlog/" + hashlib.sha1(src.encode()).hexdigest()[:16]
    if os.path.exists(key): out = open(key).read()
    else: out = mesen(src); open(key, "w").write(out)
    return compare(seed, frames, step, ev, out)
def mesen(src):
    with tempfile.NamedTemporaryFile("w", suffix=".lua", dir=R + "/build", delete=False) as f: f.write(src)
    try: out = subprocess.run([R + "/tools/mesen/Mesen", "--testrunner", "--timeout=90", R + "/build/base.nes", f.name], capture_output=True, text=True, errors="replace",
                              env=dict(os.environ, HOME=R + "/build/mesenhome"), timeout=110).stdout
    finally: os.unlink(f.name)
    return out
def compare(seed, frames, step, ev, out):
    log = {int(l.split()[1]): bytes.fromhex(l.split()[2]) for l in out.splitlines() if l.startswith("HS ")}
    import nes; nes.power(); at = dict(ev); n = 0; bad = {}; nbad = 0; first = None; late = []; middle = 0
    for fr in range(1, frames + 1):
        if fr - 1 in at: nes.N.pad[0] = at[fr - 1]
        e = nes.frame()
        if e: return seed, n, "tools/emu stopped %d at frame %d" % (e, fr)
        if fr in log:
            b = bytes(nes.N.ram); b = b[:256] + b[512:]
            if b != log[fr]:
                if fr > START and nes.N.pc != 0xFA70: middle += 1      # the sample falls into the middle of the logic: a few instructions more or less are done
                nbad += 1; dif = [i for i in range(len(b)) if b[i] != log[fr][i]]
                for i in dif: bad[i] = bad.get(i, 0) + 1
                late.append("%d:" % fr + " ".join("%03X:%02X/%02X" % (i + (256 if i > 255 else 0), b[i], log[fr][i]) for i in dif[:6])) if fr > START else None
                first = first or "first at frame %d: " % fr + " ".join("%03X:%02X/%02X" % (i + (256 if i > 255 else 0), b[i], log[fr][i]) for i in dif[:12])
            n += 1
    if nbad: return seed, n, "%d frames differ, %d of them after frame %d (the game has begun), %d of these in the middle of a frame's logic %s; before: %s ..." % (nbad, len(late), START, middle, late[:6], first)
    return seed, n, "same" if n == frames // step else "only %d samples" % n
if __name__ == "__main__":
    ap = argparse.ArgumentParser(); ap.add_argument("--seeds", type=int, default=4); ap.add_argument("--frames", type=int, default=6000); ap.add_argument("--step", type=int, default=5); a = ap.parse_args(); bad = 0
    with ProcessPoolExecutor(4) as p:
        for s, n, t in p.map(one, [(s, a.frames, a.step) for s in range(1, a.seeds + 1)]): print("seed %d: %d frames compared, %s" % (s, n, t)); bad += t != "same"
    sys.exit(bad > 0)
