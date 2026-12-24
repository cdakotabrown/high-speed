# 5 Paths: ramps, plunger lane, locks
A ball that goes up a ramp crosses other parts of the table, turns in curves and comes down somewhere else. To do that with walls would need a second map. The original makes it simple: on a ramp the ball is **a bead on a string**.

A path is
- a list of points, one per pixel of its length,
- a slope: one number, taken off the speed in each frame,
- what happens at the far end, and what at the near end, if the ball was too slow and rolled back.

A ball on it has a place and a speed along it. That is all.

`c/rails.c`
```c
static int RailStep(int b, int path) {
  u16 v = RailVel(b); u8 length = rom8(0, 0xBB04 + path);
  int sub = RailPosSub[b] + (u8)v;
  RailPosSub[b] = (u8)sub;
  u8 pos = (u8)(RailPos[b] + (v >> 8) + (sub >> 8));
  int end = 0;
  if (v & 0x8000) { if (pos >= 0xF0) { pos = 0; RailPosSub[b] = 0; end = -1; } }
  else if (pos >= length) { pos = length; end = 1; }
  RailPos[b] = pos;
  return end;
}
```

This runs four times per frame with a quarter of the speed, so that a fast ball does not jump over a place where something counts. Fourteen paths do the plunger lane, two ramps, a freeway with a jail, two locks and two kickbacks. The original's slope:

`c/rails.c`
```c
static void RailGravity(int b, int path) {
  s8 slope = (s8)rom8(0, 0xBAF6 + path);
```

## Getting on
A wall type is the mouth of a ramp. The speed the ball has becomes its speed on the path:

`c/rails.c`
```c
void RailVelFromSpeed(int b) { SetRailVel(b, (u16)(BallSpeed[b] * 2)); }                            /* F:F47C */
```

`c/walls.c`
```c
static void EnterLeftRamp(int b, u8 pos) { PathLeftRamp[b]--; SetRailPos(b, pos); RailVelFromSpeed(b); }          /* F:F476 */
```

## Getting off
At the far end the ball gets its speed back, in a direction that belongs to the path:

`c/rails.c`
```c
void LeaveRail(int b, u8 angle) {
  BallAngle[b] = angle;
  if (RailVelHi[b] & 0x80) NegateRailVel(b);
  u8 hi = RailVelHi[b];
  if (hi >= 2) { RailVelLo[b] = 0xFF; hi = 1; }
  BallSpeed[b] = (u8)((hi & 1) << 7 | RailVelLo[b] >> 1);
  AngleToVelocity(b);
}
```

The original switches gravity off for a moment after a ramp (`NoGravity`), so that the ball shoots across instead of dropping.

While a ball is on a path, walls do not matter.

## The plunger
Held, it is pulled a step per frame, up to 23. Let go, it flies back 6 steps per frame, and its strength becomes the speed of the ball that waits at place 0 of the lane (`c/plunger.c`).

## Locks
A lock is a path whose far end does not let go. A timer, or the start of multiball, moves the ball on to the next path, the one that leads out:

`c/rails.c`
```c
static void LetGoAfterWait(int b, int hole) {
  if (!(--PathTimer[b] & 0x80)) return;
  PathLock[b]++; PathTimer[b] = 0; RailVelHi[b] = 0; LockDelay[hole] = 0;
  SetRailPos(b, 0); RailVelLo[b] = 0x80;
  EjectSound();
}
```

## Which path is it on?
The original has one byte per kind of path and ball (`PathLock`, `PathJail`, `PathLeftRamp`, ...), and a long chain of `if` that asks them in order. Some count up, some down. One number for the kind and one for the path would have done.
