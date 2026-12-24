#!/usr/bin/env python3
"""Turns a table that is described as shapes into everything the game needs. Change SHAPES, FLIPPERS and PATHS, run make, play.

  python3 gen_table.py <output folder>      writes tables.inc (ca65), tables.h (C model), chr.bin, table.ppm (a look at it)

The ball is a POINT in the game. Its size is put into the walls: the collision picture has every wall drawn BALL_R pixels fatter
than the picture on the screen. So one test per pixel is enough, and all the geometry is done here, on the PC."""
import math, os, sys

OUT = sys.argv[1] if len(sys.argv) > 1 else "build"
BALL_R = 4
WALL, BUMPER, SLING, MOUTH = range(4)                   # materials: 2 bits, see bounce in ball.s

# ---- the table ---------------------------------------------------------------------------------------------------------
# free space: a box, x from 12 to 212, with round upper corners. Outside of it all is wall, the plunger lane too: a ball on a
# path (see PATHS) goes through walls.
LEFT, RIGHT, TOP, CORNER = 12, 212, 30, 56
SHAPES = [                                              # (kind, material, numbers)
    ("line", WALL, (12, 168, 72, 204, 2)),              # x0 y0 x1 y1 half thickness: the slopes down to the flippers
    ("line", WALL, (212, 168, 152, 204, 2)),
    ("line", WALL, (96, 46, 96, 58, 2)),                # two dividers at the top
    ("line", WALL, (128, 46, 128, 58, 2)),
    ("line", SLING, (40, 140, 60, 176, 2)),             # slingshots
    ("line", WALL, (40, 140, 40, 164, 2)), ("line", WALL, (40, 164, 60, 176, 2)),
    ("line", SLING, (184, 140, 164, 176, 2)),
    ("line", WALL, (184, 140, 184, 164, 2)), ("line", WALL, (184, 164, 164, 176, 2)),
    ("disc", BUMPER, (84, 84, 10)), ("disc", BUMPER, (140, 84, 10)), ("disc", BUMPER, (112, 116, 10)),
    ("disc", MOUTH, (30, 100, 6)),                      # the ramp begins here
]
FLIP_LEN, FLIP_R, FLIP_ANGLES = 28, 3, (25, 0, -28)     # degrees below the horizontal for down, middle, up
FLIP_X, FLIP_Y = (72, 152), 204                         # pivots, left and right
FLIP_COLS = 36                                          # columns from the pivot on in which a flipper can be
# Paths: corner points, rounded and cut into steps of one pixel. exit angle: 0 up, 64 right, 128 down, 192 left.
PATHS = [
    dict(points=[(228, 214), (228, 84), (222, 60), (204, 47), (174, 43)], slope=6, peak=255, exit=200),            # plunger lane
    dict(points=[(30, 112), (30, 62), (60, 44), (112, 38), (160, 46), (188, 66), (196, 96)], slope=5, peak=122, exit=128),  # ramp
]

# ---- distances ---------------------------------------------------------------------------------------------------------
def box(x, y):                                          # > 0 inside the free space: distance to its wall
    r = CORNER; cx = min(max(x, LEFT + r), RIGHT - r)
    if y < TOP + r: return r - math.hypot(x - cx, y - (TOP + r)) if x != cx else y - TOP
    return min(x - LEFT, RIGHT - x)
def line(x, y, x0, y0, x1, y1, r):
    dx, dy = x1 - x0, y1 - y0; t = ((x - x0) * dx + (y - y0) * dy) / (dx * dx + dy * dy); t = min(max(t, 0), 1)
    return math.hypot(x - x0 - t * dx, y - y0 - t * dy) - r
def dist(x, y):                                         # distance to the nearest wall (<= 0 in it), its material
    best = (box(x, y), WALL)
    for kind, mat, n in SHAPES:
        d = line(x, y, *n) if kind == "line" else math.hypot(x - n[0], y - n[1]) - n[2]
        if d < best[0]: best = (d, mat)
    return best
def normal(x, y):                                       # points away from the wall; 256 steps, 0 = up, 64 = right
    gx = dist(x + .5, y)[0] - dist(x - .5, y)[0]; gy = dist(x, y + .5)[0] - dist(x, y - .5)[0]
    return gx, gy
def angle(gx, gy): return round(math.atan2(gx, -gy) * 128 / math.pi) & 255

D = [[dist(x, y) for x in range(256)] for y in range(240)]
def solid(x, y): return y < 240 and (not (0 <= x < 256 and y >= 0) or D[y][x][0] <= BALL_R)       # below the picture all is free

# ---- collision map: tiles of 8 bytes, one bit per pixel, and one byte for each quarter: normal (6 bits), material (2) -----
tiles, walls, cmap = {}, [], []
for ty in range(32):                                    # two rows more than the picture has: a ball falls out of it before it is taken away
    for tx in range(32):
        bits = bytes(sum(0x80 >> i for i in range(8) if solid(tx * 8 + i, ty * 8 + j)) for j in range(8)); quads = []
        for q in range(4):
            gx = gy = 0; mats = {}
            for j in range(4):
                for i in range(4):
                    x, y = tx * 8 + (q & 1) * 4 + i, ty * 8 + (q >> 1) * 4 + j
                    if solid(x, y) and not all(solid(x + a, y + b) for a in (-1, 0, 1) for b in (-1, 0, 1)):      # its edge
                        n = normal(x, y); gx += n[0]; gy += n[1]; m = D[y][x][1]; mats[m] = mats.get(m, 0) + 1
            quads.append((angle(gx, gy) + 2 & 0xFC) | max(mats, key=mats.get) if mats else 0)
        k = (bits, bytes(quads)); cmap.append(tiles.setdefault(k, len(tiles)))
assert len(tiles) <= 256, "%d collision tiles, 256 fit" % len(tiles)
cbits = b"".join(k[0] for k in tiles); cwall = b"".join(k[1] for k in tiles)

# ---- mathematics ----------------------------------------------------------------------------------------------------------
sine = [round(abs(math.sin(a * math.pi / 128)) * 127) for a in range(256)]                       # without its sign, 127 = 1
arctan = [round(math.atan2(x + .5, y + .5) * 128 / math.pi) for x in range(16) for y in range(16)]     # 0 straight up/down .. 64 sideways
squares = [n * n for n in range(256)]
def push(n):                                            # what a slope adds to vx per touch, in 1/256 pixel; n = its normal / 4
    a = n * 4 * math.pi / 128; return round(28 * math.sin(a) * math.cos(a) * 2) if math.cos(a) > .05 else 0
roll = [push(n) & 255 for n in range(64)]

# ---- flippers: the height at which a ball lies on them, for each position and column; 0 = no flipper there ----------------------
def flipper_dist(x, y, a):
    a = math.radians(a); return line(x, y, 0, 0, FLIP_LEN * math.cos(a), FLIP_LEN * math.sin(a), FLIP_R)
heights = []
for a in FLIP_ANGLES:
    for c in range(FLIP_COLS):
        ys = [y for y in range(-32, 32) if flipper_dist(c, y, a) <= BALL_R]
        heights.append(FLIP_Y + ys[0] if ys else 0)
throw_x, throw_y = [], []                               # how a ball is thrown depends on nothing but the column: tune it to taste
for c in range(FLIP_COLS):
    t = c / (FLIP_COLS - 1); a = math.radians(-22 + 62 * t); v = 3.0 + 1.9 * math.sin(min(t * 1.25, 1) * math.pi / 2)
    throw_x.append(round(256 * v * math.sin(a))); throw_y.append(round(-256 * v * math.cos(a)))

# ---- paths ----------------------------------------------------------------------------------------------------------------
def cut(points):
    for _ in range(4):                                  # round the corners (Chaikin)
        q = [points[0]]
        for (x0, y0), (x1, y1) in zip(points, points[1:]): q += [(x0 * .75 + x1 * .25, y0 * .75 + y1 * .25), (x0 * .25 + x1 * .75, y0 * .25 + y1 * .75)]
        points = q + [points[-1]]
    out, need = [points[0]], 1.0
    for (x0, y0), (x1, y1) in zip(points, points[1:]):
        l = math.hypot(x1 - x0, y1 - y0); at = 0.0
        while l - at >= need: at += need; need = 1.0; out.append((x0 + (x1 - x0) * at / l, y0 + (y1 - y0) * at / l))
        need -= l - at
    assert len(out) <= 250, "path too long: %d" % len(out)
    return [(round(x), round(y)) for x, y in out]
for p in PATHS: p["cut"] = cut(p["points"]); assert not solid(*p["cut"][-1]), "path ends in a wall"

# ---- picture: background tiles, name table, colours, sprites ----------------------------------------------------------------------
GLYPH = """0:0E1111111111110E 1:040C04040404040E 2:0E1101020408101F 3:0E11010601 01110E 4:02060A12121F0202 5:1F10101E0101110E 6:0E10101E1111110E 7:1F01020204040808
8:0E11110E1111110E 9:0E1111110F01010E S:0E11100E0101110E C:0E1110101010110E O:0E1111111111110E R:1E11111E1412 1111 E:1F10101E1010101F B:1E11111E1111111E A:0E11111F11111111
L:101010101010101F G:0E1110101711110E M:111B151111111111 V:1111111111110A04 T:1F04040404040404 P:1E11111E10101010""".replace(" 01110E", "01110E").replace("1412 1111", "14121111")
glyph = {e.split(":")[0]: bytes.fromhex(e.split(":")[1]) for e in GLYPH.split()}
lanes = {pt for p in PATHS for i, pt in enumerate(p["cut"]) if i % 4 < 2}
def colour(x, y):
    d, m = D[y][x]
    if m == WALL and 220 <= x <= 236 and 40 <= y: return 1 if (x, y) in lanes else 0                  # the plunger lane is open to the eye
    if d > 0: return 1 if (x, y) in lanes else 0
    if m == MOUTH: return 1 if d > -2 else 0
    if m == WALL and d < -8: return 0
    return 3 if d > -2 else 2 if m != BUMPER or d > -7 else 1
def planes(px): return bytes(sum((px(i, j) & 1) << (7 - i) for i in range(8)) for j in range(8)) + bytes(sum((px(i, j) >> 1 & 1) << (7 - i) for i in range(8)) for j in range(8))
bg = {bytes(16): 0}; letters = {}
for ch, rows in glyph.items(): t = bytes(b << 1 for b in rows) * 2; letters[ch] = bg.setdefault(t, len(bg))
text = {}                                               # (column, row) -> letter
for s, col, row in (("SCORE", 2, 1), ("BALL", 21, 1)):
    for i, ch in enumerate(s): text[col + i, row] = letters[ch]
names = []
for ty in range(30):
    for tx in range(32):
        if (tx, ty) in text or ty < 3: names.append(text.get((tx, ty), 0)); continue
        names.append(bg.setdefault(planes(lambda i, j: colour(tx * 8 + i, ty * 8 + j)), len(bg)))
assert len(bg) <= 256, "%d background tiles, 256 fit" % len(bg)
def palette(ax, ay):                                    # one of four palettes for each 16 x 16 pixels
    mats = [D[y][x][1] for y in range(ay * 16, min(ay * 16 + 16, 240)) for x in range(ax * 16, ax * 16 + 16) if D[y][x][0] <= 0]
    return 3 if ay == 0 else 1 if BUMPER in mats else 2 if SLING in mats or MOUTH in mats else 0
attrs = [sum(palette(ax * 2 + (k & 1), ay * 2 + (k >> 1)) << (k * 2) for k in range(4) if ay * 2 + (k >> 1) < 15) for ay in range(8) for ax in range(8)]
spr = {bytes(16): 0}
ball = planes(lambda i, j: 0 if math.hypot(i - 3.5, j - 3.5) > 4 else 3 if math.hypot(i - 2.2, j - 2.2) < 1.3 else 1 if math.hypot(i - 3, j - 3) < 3.2 else 2); spr[ball] = 1
shape = []                                              # per position: list of (dx, dy, tile), 128 ends it. The right flipper is mirrored
for a in FLIP_ANGLES:
    s = []
    for cy in range(-3, 3):
        for cx in range(-1, 5):
            t = planes(lambda i, j: (lambda d: 0 if d > 0 else 3 if d > -1.2 else 2)(flipper_dist(cx * 8 + 4 + i, cy * 8 + j, a)))
            if any(t): s.append((cx * 8 + 4, cy * 8, spr.setdefault(t, len(spr))))
    shape.append(s)
chr_rom = b"".join(bg).ljust(4096, b"\0") + b"".join(spr).ljust(4096, b"\0")

# ---- out ------------------------------------------------------------------------------------------------------------------
T = {}                                                  # name -> bytes; both the assembler and the model get the same
def put(name, data): T[name] = bytes(v & 255 for v in data)
put("col_map", cmap); put("col_bits", cbits); put("col_wall", cwall)
put("sine", sine); put("arctan", arctan); put("sq_lo", squares); put("sq_hi", [s >> 8 for s in squares]); put("roll_push", roll)
put("flip_height", heights); put("throw_xl", throw_x); put("throw_xh", [v >> 8 for v in throw_x]); put("throw_yl", throw_y); put("throw_yh", [v >> 8 for v in throw_y])
put("path_slope", [p["slope"] for p in PATHS]); put("path_peak", [p["peak"] for p in PATHS]); put("path_len", [len(p["cut"]) - 1 for p in PATHS]); put("path_exit", [p["exit"] for p in PATHS])
for i, p in enumerate(PATHS): put("path%d_x" % i, [q[0] for q in p["cut"]]); put("path%d_y" % i, [q[1] for q in p["cut"]])
model = list(T)                                         # what follows is only for the picture
put("name_table", names + attrs); put("digit_tiles", [letters[str(i)] for i in range(10)])
for i, s in enumerate(shape): put("flip_shape%d" % i, [v for q in s for v in q] + [128])
os.makedirs(OUT, exist_ok=True)
consts = dict(FLIP_COLS=FLIP_COLS, FLIP_LEFT_X=FLIP_X[0], FLIP_RIGHT_X=FLIP_X[1], FLIP_Y=FLIP_Y, PATH_COUNT=len(PATHS))
with open(OUT + "/tables.inc", "w") as f:
    f.write("; made by gen_table.py\n" + "".join("%s = %d\n" % c for c in consts.items()))
    for n, d in T.items():
        f.write('%s:\n' % n + "".join("  .byte " + ",".join("$%02X" % b for b in d[i:i + 24]) + "\n" for i in range(0, len(d), 24)))
    f.write("col_row_lo:\n" + "".join("  .byte <(col_map+%d)\n" % (r * 32) for r in range(32)) + "col_row_hi:\n" + "".join("  .byte >(col_map+%d)\n" % (r * 32) for r in range(32)))
    for ax in "xy":
        for part, op in (("lo", "<"), ("hi", ">")): f.write("path_%s%s:\n  .byte %s\n" % (ax, part, ",".join("%spath%d_%s" % (op, i, ax) for i in range(len(PATHS)))))
with open(OUT + "/tables.h", "w") as f:
    f.write("/* made by gen_table.py */\n" + "".join("enum { %s = %d };\n" % c for c in consts.items()))
    for n in model: f.write("static const unsigned char %s[] = {%s};\n" % (n, ",".join(map(str, T[n]))))
    for ax in "xy": f.write("static const unsigned char *const path_%s[] = {%s};\n" % (ax, ",".join("path%d_%s" % (i, ax) for i in range(len(PATHS)))))
open(OUT + "/chr.bin", "wb").write(chr_rom)
with open(OUT + "/table.ppm", "wb") as f:               # walls as the ball feels them, over the picture
    f.write(b"P6 256 240 255\n" + b"".join(bytes([(0, 90, 160, 255)[colour(x, y)], 110 if solid(x, y) else 0, 60 if (x, y) in lanes else 0]) for y in range(240) for x in range(256)))
print("%d collision tiles, %d background tiles, %d sprite tiles, paths %s, tables %d bytes" % (len(tiles), len(bg), len(spr), [len(p["cut"]) for p in PATHS], sum(map(len, T.values()))))
