# 2 The ball
## Position and speed
One byte for the pixel, one for 1/256 pixel. That fraction is what makes gravity possible: 9/256 pixel per frame is nothing in one frame and 5 pixels per frame after two seconds and a half.

Balls are **arrays, one per property**, with the ball's number in X:

`docs/wiki/example/src/main.s`
```asm
kind:       .res BALLS
xs:         .res BALLS          ; 1/256 pixel
xp:         .res BALLS          ; pixel
ys:         .res BALLS
yp:         .res BALLS
vxl:        .res BALLS          ; velocity, signed, 1/256 pixel per frame
vxh:        .res BALLS
vyl:        .res BALLS
vyh:        .res BALLS
```

`lda yp,x` reads any ball's height. An array of structures would need a multiplication or a pointer for the same.

The original keeps a speed as amount and direction (`BallVX`, `BallLeft`), the starter as a signed number. Signed is less code for gravity, amounts are less code for walking and bouncing. Either works; do not mix them.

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

`docs/wiki/example/src/ball.s`
```asm
clc                           ; gravity
lda vyl,x
adc #GRAVITY
sta vyl,x
lda vyh,x
adc #0
sta vyh,x
bmi @fine
cmp #>MAX_FALL
bcc @fine
bne @clamp
lda vyl,x
cmp #<MAX_FALL+1
bcc @fine
@clamp:
lda #<MAX_FALL
sta vyl,x
lda #>MAX_FALL
sta vyh,x
@fine:
```

**Always have a limit.** With a pixel by pixel walk ([page 3](03-walls.md)) a fast ball is safe, but it costs time, and nobody can play it.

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

**x, y to speed.** The square root, one bit at a time. With a table of squares there is no multiplication in it:

`docs/wiki/example/src/math.s`
```asm
lda #0                        ; the root, bit by bit from the top: is (speed | bit) squared still not too much?
sta speed
lda #$80
sta t0
@root:
lda speed
ora t0
tay
lda sum
cmp sq_lo,y
lda sum+1
sbc sq_hi,y
bcc :+
sty speed
: lsr t0
bne @root
```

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

### Traps
- **Rounding eats slow balls.** Each conversion rounds down. A ball that rolls slowly along a slope loses all its speed in it. Both games add a small push down the slope at each touch: see "Rolling" on [page 3](03-walls.md).
- **A comparison's result dies in the next shift.** `cmp #24`, then `lsr a`, then `bcc` branches on the bit that was shifted out. The starter had this mistake; every ball lost a little too much speed, and only the comparison with the C model showed it.

## Chance
A pinball table without chance repeats itself: a ball can bounce between two bumpers for ever. A shift register is enough:

`docs/wiki/example/src/math.s`
```asm
random:
  lda rng+1
  lsr a
  sta rng+1
  lda rng
  ror a
  sta rng
  bcc :+
  lda rng+1
  eor #$B4
  sta rng+1
: lda rng
  rts
```

It must not start with 0. The original also mixes in the pads and the frame counter, so that no two games are alike. For your tests that is no obstacle, as long as the same buttons in the same frames give the same game.
