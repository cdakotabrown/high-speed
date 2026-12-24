/* 5:C37A. The flippers. Six frames from down (0) to up (5); they move 2 frames per frame up and down.
 * A flipper is a height for each pixel of its length, for each of three positions. The ball is compared with that line
 * before and after the flipper moves: if the line passed the ball, the ball is thrown, and how fast depends only on how
 * far out on the flipper it was. */
#include "game.h"

enum { HEIGHTS = 0xC4B1, UNDERSIDE = 0xC54A, UPPER = 0x54 };    /* bank 5; the third part of the tables is the upper flipper */

/* 5:C42E. The place in the height tables for the ball, or -1 if it is over no flipper that works. */
typedef struct { int at; u8 along; s8 side; } OverFlipper;      /* side: -1 upper, 0 left, 1 right */
static OverFlipper WhichFlipper(int b) {
  OverFlipper none = { -1, 0, 0 };
  if (BallGone[b] || BallPage[b] != 1) return none;
  u8 x = BallX[b];
  if (!(BallY[b] & 0x80)) {
    if (x < 0xA1 || x >= 0xB8 || (FlipUpper & 0x80)) return none;
    u8 along = x - 0xA1, at = (u8)(along + rom8(5, 0xC4AE + (FlipUpper >> 1)));
    if (!rom8(5, HEIGHTS + at)) return none;
    return (OverFlipper){ at, along + 0x1C, -1 };
  }
  int side; u8 along;
  if (x >= 0x7C && x < 0x98) { side = 1; along = 0x1B - (x - 0x7C); }
  else if (x >= 0x58 && x < 0x74) { side = 0; along = x - 0x58; }
  else return none;
  u8 frame = FlipLeftRight[side];
  if (frame & 0x80) return none;
  return (OverFlipper){ (u8)(along + rom8(5, 0xC4AB + (frame >> 1))), along, (s8)side };
}
static void Throw(int b, OverFlipper f) {                                                           /* 5:C5F7 */
  BallY[b] = rom8(5, HEIGHTS + f.at); BallYSub[b] = 0; BallUp[b] = 1;
  BallVXLo[b] = rom8(5, 0xC701 + f.along); BallVXHi[b] = rom8(5, 0xC734 + f.along);
  BallVYLo[b] = rom8(5, 0xC668 + f.along); BallVYHi[b] = rom8(5, 0xC69B + f.along) + 1;
  BallLeft[b] = (f.side < 0 ? 0 : f.side) ^ rom8(5, 0xC767 + f.along);
}
static void Drop(int b) { BallUp[b] = 0; BallVYLo[b] = 0; BallVYHi[b] = 1; }                        /* 5:C65A */
static void PushDownBelow(int b, OverFlipper f, u8 upper_before) {                                  /* 5:C645 */
  u8 under = rom8(5, UNDERSIDE + f.at);
  if (f.at >= UPPER) {                                         /* the upper flipper does not move onto a ball below it */
    if (under) { FlipUpper = upper_before; Drop(b); }
    return;
  }
  BallY[b] = under; BallPage[b] = under ? 1 : 2;
  Drop(b);
}

void UpdateFlippers(void) {
  for (int b = 2; b >= 0; b--) {
    OverFlipper f = WhichFlipper(b);
    BallUnder[b] = f.at < 0 ? 0xFF : BallY[b] > rom8(5, HEIGHTS + f.at);
  }
  if (!DialAnimation && (PadPressed & 0x8F)) DialFrame = rom8(5, 0xC79D + (DialFrame & 0x3F));

  u8 upper_before = ram[0x61] = FlipUpper;
  for (int i = 2; i >= 0; i--) {
    u8 *frame = &FlipLeftRight[i];
    if (*frame & 0x80) continue;                               /* broken */
    bool tilted = TiltLeft & 0x80;
    if (!tilted && i != 2 && FlipperIced[i] == 1 && (FrameCount & 3)) continue;     /* slow: one frame in four */
    if (!tilted && (PadHeld & rom8(5, 0xC79A + i))) *frame = *frame + 2 >= 6 ? 5 : *frame + 2;
    else *frame = (u8)(*frame - 2) & 0x80 ? 0 : *frame - 2;
  }

  for (int b = 2; b >= 0; b--) {
    OverFlipper f = WhichFlipper(b);
    if (f.at < 0) continue;
    u8 y = BallY[b], top = rom8(5, HEIGHTS + f.at), under = rom8(5, UNDERSIDE + f.at), was = BallUnder[b];
    bool act;
    if (y <= top) act = was != 0 && !(was & 0x80);             /* now above, was below: the flipper went down past it */
    else if (f.at < UPPER ? under == 0 : (under & 0x80) != 0) act = true;
    else if (f.at >= UPPER && under == 0) act = false;
    else act = under > y || was == 0;                          /* inside the flipper, or it swept over the ball */
    if (!act) continue;
    if (was & 0x80) Throw(b, f);
    else if (was) PushDownBelow(b, f, upper_before);
    else if (f.at < UPPER || top) Throw(b, f);
  }
}
