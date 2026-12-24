# 2 The ball
## Position and speed
One byte for the pixel, one for 1/256 pixel. That fraction is what makes gravity possible: 9/256 pixel per frame is nothing in one frame and 5 pixels per frame after two seconds and a half.

Balls are **arrays, one per property**, with the ball's number in X: `BallX`, `BallY`, `BallVXLo` ... each have three places (`cfg/ram.d/ball.txt`).

`lda BallY,x` reads any ball's height. An array of structures would need a multiplication or a pointer for the same.

A speed is kept as amount and direction (`BallVXLo`, `BallVXHi`, `BallLeft`), not as a signed number. That is less code for walking and bouncing, and more for gravity.

## Gravity

`c/math.c`
```c
void GravityStep(int b) {
  if (!NoGravity[b]) { PushDown(b, 9); return; }
  u8 used = (u8)(MaxVX - BallVXHi[b]);
  NoGravity[b] = NoGravity[b] >= used ? NoGravity[b] - used : 0;
}
```

Constant, every frame, no exceptions but one: after a ramp it is switched off for a moment, so that the ball flies across the table as if it came from above. There is code for sideways friction, and its constant is 0: the walls take enough.

**There is a limit**, 4 pixels per frame sideways and 5 up or down. With the walk pixel by pixel ([page 3](03-walls.md)) a faster ball would be safe, but it would cost time, and nobody could play it.

## Two descriptions of the same movement
To *move*, you want x and y. To *bounce*, you want an angle and a speed, because then a wall is one subtraction. The game converts when a ball hits something, and only then.

Angles have 256 steps, so they fit a byte and wrap around by themselves: 0 up, 64 right, 128 down, 192 left. Speed is in 1/32 pixel per frame, one byte for up to 8 pixels.

**x, y to angle.** Double both until the larger one fills four bits, then look into a table of 16 x 16:

`c/math.c`
```c
u8 QuarterAngle(u16 vx, u16 vy) {
  for (int i = 0; i < 11 && !((vx | vy) & 0x0800); i++) { vx <<= 1; vy <<= 1; }
  return rom8(14, ARCTAN + (u8)((vx >> 8) << 4 | vy >> 8));
}
```

`c/math.c`
```c
u8 VelocityAngle(int b) {
  u8 q = QuarterAngle((u16)(get16(BallVXLo, BallVXHi, b) << 1), (u16)(get16(BallVYLo, BallVYHi, b) << 1));
  if (BallLeft[b]) return BallUp[b] ? 0xC0 | q : (u8)(0xBF - q);
  return BallUp[b] ? (u8)(0x3F - q) : 0x40 | q;
}
```

**x, y to speed** is a square root (`VelocityToSpeed` in `c/math.c`).

**Back again** with one table of sines; the cosine is the same table 64 steps further:

`c/math.c`
```c
void AngleToVelocity(int b) {
  u8 a = BallAngle[b], s = BallSpeed[b];
  set16(BallVXLo, BallVXHi, b, (u16)(s * rom8(14, SINE + a) >> 4));
  BallLeft[b] = a >= 0x80;
  set16(BallVYLo, BallVYHi, b, (u16)(s * rom8(14, SINE + (u8)(a + 0x40)) >> 4));
  BallUp[b] = a < 0x40 || a >= 0xC0;
}
```

### A trap
**Rounding eats slow balls.** Each conversion rounds down. A ball that rolls slowly along a slope loses all its speed in it. The game adds a small push down the slope at each touch: see "Rolling" on [page 3](03-walls.md).
## Chance
A pinball table without chance repeats itself: a ball can bounce between two bumpers for ever. `NextRandom` in `c/math.c` is a shift register that also mixes in the pads and the frame counter, so that no two games are alike. The same buttons in the same frames still give the same game, which is what the tests of this project live on.
