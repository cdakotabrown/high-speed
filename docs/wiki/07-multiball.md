# 7 Several balls
## Plan it from the first day
Write every routine with the ball's number in X, and make every property of a ball an array, even if there is only one. The starter does: SELECT brings in a second ball, and no routine knows about it.

Keep apart what belongs to a ball (its place, its path, "hit nothing so far") and what belongs to the frame.

## Time
Each ball costs a walk through the map and perhaps a bounce. The original's ways of saving time:
- Only **one** ball bounces per frame. If several hit something, the others go back to where they were and try again in the next frame. Which one is first changes from frame to frame.
- Only one ball's picture is redrawn per frame.
- Balls hit each other only in every other frame, and of three balls only one pair is looked at.

`c/balls.c`
```c
for (int b = 2; b >= 0; b--) {
  CurBall = (u8)b;
  if (NoHit[b]) continue;
  if (BallOrder >> 1 == b) b = ResolveHit(b); else RestoreStartPosition(b);
```

Nobody sees any of this in a game.

## Ball against ball
Closer than 10 pixels? Then both fly apart along the line between them, each a little faster:

`c/balls.c`
```c
if ((dx >> 8) * (dx >> 8) + (dy >> 8) * (dy >> 8) >= 10 * 10) return false;
SoundCh3 = 0x22;
u8 a = Side(left, up, QuarterAngle((u16)dx, (u16)dy));
VelocityToSpeed(p); VelocityToSpeed(q);
CurBall = (u8)q;
BallAngle[p] = a; BallAngle[q] = a + 0x80;
for (int i = 0; i < 2; i++) {
  int b = i ? p : q;
  BallSpeed[b] = BallSpeed[b] + 0x10 > 255 ? 255 : BallSpeed[b] + 0x10;
  AngleToVelocity(b);
}
return true;
```

Their old directions do not matter at all, which is wrong as physics and looks right. A real exchange of impulses would not be noticed. (The starter's two balls pass through each other. This is the first thing to add, and `VelocityToSpeed` and `AngleToVelocity` are
there as `to_polar` and `from_polar`.)

## Rules
- **When is a ball lost?** When no other is left. The starter asks `kind + 0 | kind + 1`.
- **When does multiball end?** In the original with the second lost ball: `DrainBall` counts `Phase` up from 7 to 8, or back to 0.
- **Which one does the camera follow?** The lowest that is not waiting in a lock ([page 8](08-screen.md)).
- **Bringing in the next ball** waits until the camera is all the way down, so the player sees it.
