/* 4:A216 (its first half; the second, from A297 on, draws it). Held A pulls the plunger a step per frame up to 23, let go
 * it flies back 6 steps per frame. When it is back it shoots the ball that waits in the lane. */
#include "game.h"
enum { LANE_BASE_SPEED = 0xC0, LONG_PULL = 13 };

void UpdatePlunger(void) {
  u8 pull = PlungerPull;
  if (PadHeld & 0x80) { PlungerPull = pull + 1 == 24 ? 23 : pull + 1; return; }
  if (!PlungerRelease) PlungerRelease = pull;                   /* how far it was pulled */
  pull = (u8)(pull - 6);
  if (!(pull & 0x80)) { PlungerPull = pull; return; }
  PlungerPull = 0;
  if (!PlungerRelease) return;
  for (int b = 2; b >= 0; b--) {
    if (BallGone[b] || PathPlunger[b] || RailPos[b] || RailPosSub[b]) continue;
    u8 p = PlungerRelease;
    /* after a long pull the ball can fly into the lock hole; it is slowed there by what was missing to a full pull */
    PlungePower = (u8)((23 - p) * 6);
    PlungedBall = p >= LONG_PULL ? (u8)b : 0xFF;
    u8 step = (u8)(rom8(4, 0xA96B + p) * 4 + rom8(4, 0xA983 + p));
    set16(RailVelLo, RailVelHi, b, (u16)((step * 4 & 0x1FF) + LANE_BASE_SPEED));
    ScoreDirty |= 0x80;
    SoundCh3 = 0x0C;
  }
  PlungerRelease = 0;
}
