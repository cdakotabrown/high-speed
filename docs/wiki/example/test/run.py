#!/usr/bin/env python3
"""Plays the ROM in Mesen2 without a window and lets the C model check the state after every frame.

  test/run.py [--games 6] [--frames 6000] [--shots 200,900]      needs MESEN=<path of the Mesen2 program>

The buttons are made up by a script, but the model takes them out of the ROM's own state: so it does not matter which frame a press
arrives in. Also tells how long the longest frame took."""
import argparse, os, random, re, subprocess, sys, tempfile
from concurrent.futures import ProcessPoolExecutor
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); B = HERE + "/build"
LUA = """
local M, R, frame, cur, start, worst = emu.memType.nesInternalRam, emu.memType.nesMemory, 0, 0, 0, 0
local names, at, shots, hx, hist, late = {"right","left","down","up","start","select","b","a"}, {}, {}, {}, 0, 0
for f, v in string.gmatch(PADS, "(%d+):(%d+)") do at[tonumber(f)] = tonumber(v) end
for f in string.gmatch(SHOTS, "%d+") do shots[tonumber(f)] = true end
for k = 0, 255 do hx[k] = string.format("%02X", k) end
emu.addEventCallback(function()
  local t = {} for k = 0, 7 do if cur >> k & 1 == 1 then t[names[k + 1]] = true end end
  emu.setInput(t, 0, 0)
end, emu.eventType.inputPolled)
emu.addMemoryCallback(function() start = emu.getState()["cpu.cycleCount"] end, emu.callbackType.exec, GAME)
emu.addMemoryCallback(function()
  frame = frame + 1; if frame > FRAMES then emu.stop(1) return end      -- something went wrong in the last call
  if at[frame] then cur = at[frame] end
  if AIM and frame > 30 then                             -- plays with its eyes open: hits a ball that comes to a flipper, shoots at once
    local function r(name, b) return emu.read(name + b, M, false) end
    local v = frame % 64 < 4 and r(PLAYING, 0) == 0 and 16 or 0
    if frame % 1500 == 700 then v = v | 32 end           -- a second ball
    for b = 0, 1 do
      local k, y = r(KIND, b), r(YP, b)
      if k == 2 and r(PATH, b) == 0 and r(PP, b) == 0 and r(PULL, 0) < 31 - frame // 64 % 16 then v = v | 4 end
      if k == 1 and y > 196 and y < 222 and math.random(4) > 1 then v = v | (r(XP, b) < 112 and 2 or 128) end
    end
    cur = v
  end
  local took = emu.getState()["cpu.cycleCount"] - start; if took > worst then worst = took end
  if took > 27000 then late = late + 1 end
  local t = {} for a = STATE, STATE_END - 1 do t[#t + 1] = hx[emu.read(a, M, false)] end
  print("F " .. table.concat(t))
  if frame >= FRAMES then 
    local n, t = emu.getAccessCounters(emu.memType.nesPrgRom, emu.counterType.execCount), {}
    for a = 0, CODE_SIZE - 1 do t[#t + 1] = n[a] > 0 and "1" or "0" end
    print("RAN " .. table.concat(t)); print("WORST " .. worst .. " LATE " .. late); emu.stop(0) end
end, emu.callbackType.exec, DONE)
emu.addEventCallback(function()
  if shots[frame] then shots[frame] = nil
    print("SHOT " .. frame .. " " .. (emu.takeScreenshot():gsub(".", function(c) return hx[c:byte()] end))) end
end, emu.eventType.endFrame)
"""
def pads(seed, frames):                                 # RIGHT 1 LEFT 2 DOWN 4 UP 8 START 16 SELECT 32 B 64 A 128
    r = random.Random(seed); f, v, out = 30, 0, [(20, 16), (24, 0)]
    while f < frames:
        x = r.random()
        if x < .12: v, n = 4, r.randrange(5, 60)
        elif x < .2: v, n = 16, 4
        elif x < .24 and seed % 2: v, n = 32, 3
        else: v = (2 if r.random() < .5 else 0) | (128 if r.random() < .5 else 0) | (64 if r.random() < .1 else 0); n = r.randrange(3, 30)
        out.append((f, v)); f += n
    return out
def code_size(): return int(re.search(r"^CODE +\w+ +\w+ +(\w+)", open(B + "/map.txt").read(), re.M)[1], 16)
def one(a):
    seed, frames, shots = a
    lab = {m[2]: int(m[1], 16) for m in re.finditer(r"al (\w+) \.(\w+)", open(B + "/labels.txt").read())}
    head = 'PADS="%s"\nSHOTS="%s"\nFRAMES=%d STATE=%d STATE_END=%d DONE=%d GAME=%d\nAIM=%s PLAYING=%d KIND=%d YP=%d XP=%d PATH=%d PP=%d PULL=%d CODE_SIZE=%d\nmath.randomseed(%d)\n' % (",".join("%d:%d" % p for p in pads(seed, frames)), shots if seed == 1 else "", frames, lab["state"], lab["state_end"], lab["frame_done"], lab["game_frame"],
        "true" if seed % 2 == 0 else "false", *(lab[n] for n in ("playing", "kind", "yp", "xp", "path", "pp", "pull")), code_size(), seed)
    with tempfile.NamedTemporaryFile("w", suffix=".lua", dir=B, delete=False) as f: f.write(head + LUA)
    try: out = subprocess.run([os.environ["MESEN"], "--testrunner", "--timeout=90", B + "/pinball.nes", f.name], capture_output=True, text=True, errors="replace", timeout=110).stdout
    finally: os.unlink(f.name)
    for l in out.splitlines():
        if l.startswith("SHOT"): open(B + "/shot%s.png" % l.split()[1], "wb").write(bytes.fromhex(l.split()[2]))
    r = subprocess.run([B + "/model"], input=out, capture_output=True, text=True)
    w = re.search(r"WORST (\d+) LATE (\d+)", out)
    ran = re.search(r"RAN (\d+)", out)
    return r.returncode or not w, ran and ran[1], "game %d: %s, longest frame %s cycles, %s over 27000" % (seed, r.stdout.strip() or "nothing came back: " + out[:300], *(w.groups() if w else "??"))
if __name__ == "__main__":
    p = argparse.ArgumentParser(); p.add_argument("--games", type=int, default=6); p.add_argument("--frames", type=int, default=6000); p.add_argument("--shots", default=""); a = p.parse_args()
    if "MESEN" not in os.environ: sys.exit("set MESEN to the path of the Mesen2 program")
    bad = 0; ran = [False] * code_size()
    with ProcessPoolExecutor(6) as ex:
        for b, x, t in ex.map(one, [(s, a.frames, a.shots) for s in range(1, a.games + 1)]):
            print(t); bad |= bool(b)
            if x and not b: ran = [i or j == "1" for i, j in zip(ran, x)]
    # which instructions never ran in a game that agreed? The listing says where instructions are.
    never, at = [], ""
    for l in open(B + "/main.lst"):
        m = re.match(r"([0-9A-F]{6})r \d  (.{11}) ?(.*)", l)      # address, bytes, text
        if not m: continue
        text = m[3].split(";")[0].strip()
        if re.match(r"[a-z@]\w*:", text): at = text.split(":")[0] if text[0] != "@" else at.split("@")[0] + text.split(":")[0]
        if m[2].strip() and re.match(r"(:? *)[a-z]{3}( |$)", text) and int(m[1], 16) < len(ran) and not ran[int(m[1], 16)]: never.append("%s: %s" % (at, text))
    print("%d instructions never ran: %s" % (len(never), " / ".join(never)))
    print("test: FAIL" if bad else "test: PASS"); sys.exit(bad)
