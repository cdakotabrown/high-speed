# 4 Flippers
A real flipper is a turning lever that meets a rolling ball. Neither the original nor the starter calculates any of it. That is not laziness: a table gives the player the same shot from the same place every time, and that is what one learns in a pinball game.

## A flipper is a line of heights
For each position of the flipper and each column of pixels: the height at which a ball lies on it. Three positions are enough, in the original and in the starter, for the collision and for the picture. The ball's size is in the heights already.

`docs/wiki/example/gen_table.py`
```python
heights = []
for a in FLIP_ANGLES:
    for c in range(FLIP_COLS):
        ys = [y for y in range(-32, 32) if flipper_dist(c, y, a) <= BALL_R]
        heights.append(FLIP_Y + ys[0] if ys else 0)
```

## Did the line pass the ball?
Before the flippers move, note for each ball whether it is above or below the line. Move. Look again. If a ball was above and is not any more, the flipper has hit it. It does not matter how fast either of them was, nothing can slip through.

The original:

`c/flippers.c`
```c
static void Throw(int b, OverFlipper f) {                                                           /* 5:C5F7 */
  BallY[b] = rom8(5, HEIGHTS + f.at); BallYSub[b] = 0; BallUp[b] = 1;
  BallVXLo[b] = rom8(5, 0xC701 + f.along); BallVXHi[b] = rom8(5, 0xC734 + f.along);
  BallVYLo[b] = rom8(5, 0xC668 + f.along); BallVYHi[b] = rom8(5, 0xC69B + f.along) + 1;
  BallLeft[b] = (f.side < 0 ? 0 : f.side) ^ rom8(5, 0xC767 + f.along);
}
```

The starter:

`docs/wiki/example/model/model.c`
```c
if (S.y[b] < h) { S.over[b] = 1; continue; }
if (!S.over[b]) continue;                                      /* it is below: the flipper does not touch it */
S.y[b] = h; S.ys[b] = 0;                                       /* the flipper's line has passed the ball, or the ball the line */
if (rises[i]) {
  int v = (s16)(throw_xl[c] | throw_xh[c] << 8); set_vx(b, i ? -v : v); set_vy(b, (s16)(throw_yl[c] | throw_yh[c] << 8)); continue;
}
int v = vy(b); set_vy(b, v >= 0x0100 ? -(v >> 2) : 0);         /* a small hop, or it lies on it */
int way = S.flip[i] == 0 ? 20 : S.flip[i] == 1 ? 0 : -20;      /* rolls to the tip, or to the pivot if the flipper is up */
set_vx(b, vx(b) + (i ? -way : way));
```

There are three cases once the line has passed the ball:

| | what happens |
|---|---|
| the flipper is going up | **thrown**: put on the line, speed from a table by column |
| it stands, the ball falls hard | a small hop with a quarter of the speed |
| it stands, the ball is slow | lies on it and rolls: to the tip if the flipper is down, to the pivot if it is held up |

The last line is what makes *catching* a ball possible, and with it aiming.

## The table of shots
This is where your game gets its feel, so make it easy to change:

`docs/wiki/example/gen_table.py`
```python
throw_x, throw_y = [], []                               # how a ball is thrown depends on nothing but the column: tune it to taste
for c in range(FLIP_COLS):
    t = c / (FLIP_COLS - 1); a = math.radians(-22 + 62 * t); v = 3.0 + 1.9 * math.sin(min(t * 1.25, 1) * math.pi / 2)
    throw_x.append(round(256 * v * math.sin(a))); throw_y.append(round(-256 * v * math.cos(a)))
```

From the pivot to the tip the angle goes from 22 degrees outward to 40 degrees inward and the speed from 3 to 4.9 pixels per frame. The right flipper is the mirror of the left.

Lay it out backwards: decide which ramp or target should be hit from where on the flipper, then choose the angles. How fast the ball arrived is ignored completely, in the original too.

## Details that are felt
- **Up at once.** The original is up three frames after the button, the starter after two. Read the pad in the same frame in which you move the flippers.
- **Only from above.** A ball below a flipper must not be lifted by it. That is what `over` is for.
- **Two buttons for the right one** (A or B in the starter) cost nothing and help a lot of thumbs.
- A tilt switches the flippers off: one test in one place.
