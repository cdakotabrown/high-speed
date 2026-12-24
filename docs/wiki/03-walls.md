# 3 Walls
## The ball is a point
Draw every wall fatter by the radius of the ball, in a second picture that the player never sees. Then the ball is one pixel, and "does it touch?" is one bit. Round ends, corners and gaps all come out right without a line of code.

The original has such a map of its table: 8 x 8 tiles with one bit per pixel, separate from the tiles on the screen. The starter makes both pictures from one list of shapes:

`docs/wiki/example/gen_table.py`
```python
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
```

`docs/wiki/example/gen_table.py`
```python
def solid(x, y): return y < 240 and (not (0 <= x < 256 and y >= 0) or D[y][x][0] <= BALL_R)       # below the picture all is free
```

Testing a pixel: row and column give a tile, the tile gives eight bytes, the ball's lower bits pick one bit of them.

`c/walk.c`
```c
static bool Solid(int b, u8 tile) { return rom8(8, TILE_BITS + tile * 8 + (BallY[b] & 7)) & 0x80 >> (BallX[b] & 7); }
```

## Walk, do not jump
At 5 pixels per frame a ball can be on the other side of a thin wall in the next frame. So its way is walked, one pixel in x and one in y at a time, and the last free place is remembered:

`c/walk.c`
```c
void WalkBall(int b) {
  StepsLeft[0] = BallVXLo[b]; StepsLeft[1] = BallVXHi[b]; StepsLeft[2] = BallVYLo[b]; StepsLeft[3] = BallVYHi[b];
  StartXSub[b] = BallXSub[b]; StartX[b] = BallX[b];
  StartYSub[b] = BallYSub[b]; StartY[b] = BallY[b]; StartPage[b] = BallPage[b];
  u8 tile = TileUnder(b);
  for (;;) {
    FreePos[0] = BallXSub[b]; FreePos[1] = BallX[b];
    FreePos[2] = BallYSub[b]; FreePos[3] = BallY[b]; FreePos[4] = BallPage[b];
    bool x = StepX(b, &StepsLeft[1], &StepsLeft[0]);
    bool y = StepY(b, &StepsLeft[3], &StepsLeft[2]);
    if (!x && !y) { MarkFreeMove(b, tile); return; }
    if (BallX[b] >> 3 != FreePos[1] >> 3 || BallY[b] >> 3 != FreePos[3] >> 3) tile = TileUnder(b);
    if (Solid(b, tile)) { MarkHit(b, tile); return; }
  }
}
```

- The tile is looked up again only when the ball enters another one. Most steps stay inside a tile.
- Both axes step together, so a ball can slip through a diagonal wall that is a single pixel thin. Fat walls take care of that.
- Hits are only *noted* here; the bounce comes after all balls have moved. With one ball you can bounce at once, as the starter does.

**The step itself** has whole pixels first and the fraction last:

`c/walk.c`
```c
static bool StepX(int b, u8 *whole, u8 *frac) {
  int dir = BallLeft[b] ? -1 : 1;
  if ((s8)--*whole < 0) {
    int s = BallXSub[b] + dir * *frac;
    BallXSub[b] = (u8)s; *frac = 0;
    if (s >= 0 && s < 256) return false;
  }
  BallX[b] = (u8)(BallX[b] + dir);
  return true;
}
```

## Which wall was it?
The tile that was hit and the **quarter** of it (4 x 4 pixels) give one byte. That is fine enough for curves, and four bytes per tile are cheap:

`c/walls.c`
```c
int BounceOffWall(int b, int quadrant) {
  BallAngle[b] = VelocityAngle(b);
  VelocityToSpeed(b);
  int map = rom8(6, 0xA001) | rom8(6, 0xA002) << 8;             /* the operand of the jump at the head of bank 6 */
  u8 type = romp(6, map + HitTile[b] * 4 + quadrant);
  SlowDown(b, rom8(1, 0xC03A + type));
  HitWallType(b, type);
```

The original has 96 wall types with a routine for each: slopes, bumpers, slingshots, mouths of ramps, posts. A `switch` over types is a good plan if your walls differ much. For a small table the starter packs all into the byte: 6 bits of direction and 2 bits of
material. The generator measures the direction from the shapes, so nobody types it in.

## The bounce
With angles a mirror is one subtraction. For a wall that looks in direction `n`:

    new angle = 2 * n + 128 - old angle

The original has a constant for each slope instead of `2 * n + 128`, and first asks whether the ball is on its way out already. **That question matters**: without it a ball that touches twice is turned back into the wall.

`c/walls.c`
```c
static Mirror Reflect(int b, int slope) {
  const Slope *s = &slopes[slope]; u8 a = BallAngle[b];
  if ((u8)(a - s->first) >= 0x80) return (Mirror){ false, a };
  if (a >= s->odd_from && a <= s->odd_to) return (Mirror){ true, (u8)(s->odd_sum + s->odd_sign * a) };
  return (Mirror){ true, (u8)(s->sum - a) };
}
```

In the starter the angle is counted from the wall's direction, which makes the rest easy. Here is the same in the C model, with what a wall takes away:

`docs/wiki/example/model/model.c`
```c
u8 r = n + 128 - angle;                                          /* the new way, counted from the wall's normal: new = 2n + 128 - old */
if ((u8)(r + 64) < 128) {                                        /* else it is leaving already */
  bool minus = r & 0x80; u8 m = minus ? -r : r;                  /* 0 straight off the wall .. 64 along it */
  if (mat != 1) {
    if (m < 24) speed -= speed >> 2; else if (m < 44) speed -= speed >> 3;                /* hard hits lose speed ... */
    m += (u8)(64 - m) >> 2;                                      /* ... and flatten, so that a ball can begin to roll */
  }
  angle = minus ? n - m : n + m;
```

## Rolling
A ball on a slope is the hardest case. It hits the wall in every frame, a tiny bit. Three things make it roll instead of stick:

1. **Flatten.** The way out is flatter than the way in, so that hops die out.
2. **Push.** Every touch of a slope adds a little speed down along it. The original does it by type (`RollRight(b, 0x28)`), the starter by a table over the direction.
3. **Go back on the blocked axis only.** The original puts a ball that hit something back to the last free place on both axes, and then needs special floors on which the ball is *set* on the line and moved sideways. In the starter only the axis that is blocked is
   taken back. Before that change balls were found lying on slopes 1,571 times in 100 test games; after it 73 times.

`docs/wiki/example/src/ball.s`
```asm
; Back to the last free pixel, but only on the axis that is blocked. With both a ball could never roll down a slope.
lda movedx
beq @y_back                   ; only y came to a new pixel
lda movedy
beq @x_back
lda fry                       ; both: is the new x free by itself?
sta ty
jsr solid
beq @y_back
lda frx                       ; the new y?
sta tx
lda yp,x
sta ty
jsr solid
beq @x_back
jsr @put_x
```

The original's push, for a ball that rolls to the right:

`c/math.c`
```c
static void AtLeast(int b, u8 n) { if (!BallVXHi[b] && BallVXLo[b] < n) BallVXLo[b] = n; }
void RollRight(int b, u8 n) { if (BallLeft[b]) PushRight(b, n >> 1); else { AtLeast(b, n); PushRight(b, n); } }
```

## Bumpers and slingshots
A bumper is a wall that adds speed and is not exact:

`c/walls.c`
```c
static void Bumper(int b, Mirror m, u8 which) {
  BumperHit = which;
  if (!(TiltLeft & 0x80)) WallSound = 0x0A;
  BallSpeed[b] = AddClamped(BallSpeed[b], 0x20);
  m.angle = (u8)(m.angle + rom8(0, 0xB591 + (NextRandom() & 7)));
  Apply(b, m);
  if (!(TiltLeft & 0x80)) { BumperTimer = 4; AddScore(2, 5); }
}
```

A slingshot throws in a fixed direction, more or less. In the starter it only fires if it is hit with some force, or a ball that leans on it would be shot around for ever:

`docs/wiki/example/model/model.c`
```c
else if (mat == 2 && speed >= 24) { speed += 48; angle = n + (random_byte() & 7) - 4; add_score(3, 10); sound(S_SLING); }
```

## The ball that stops anyway
There is always a place you did not think of. Count the frames in which a ball does not leave its pixel, and throw it out:

`c/balls.c`
```c
if (StillFrames[b] >= 50) { ThrowDiagonally(b, NextRandom() & 3); return; }
```

The original also has a list of places where balls are known to wedge, and throws them out after the second hit there. Let a program play your table for hours and print where the counter fires: that is how you find them (`make play-model` in the starter).
