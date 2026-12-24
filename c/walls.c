/* What happens when the ball touches something. The collision tile and the quarter of it that was touched give a wall type;
 * a type is a slope with an extra (a bumper's kick, a slingshot, the mouth of a ramp ...). Table of handlers at 1:C104. */
#include "game.h"

/* ---- mirrors ------------------------------------------------------------------------------------------------------
 * F:E9B2-EBAB, 1:C33C, 1:C52D, 1:C572, 0:B4C5, F:F214, F:F271. In the ROM every slope is a routine of its own with two or
 * three branches; all of them compute  new = sum - old  for the half circle of angles that runs into the wall.
 * A ball that already leaves the wall is not turned. `odd` marks the few angles where the original computes something else:
 * these look like slips of its authors and are kept. */
typedef struct { u8 first, sum, odd_from, odd_to; s8 odd_sign; u8 odd_sum; } Slope;     /* odd: new = odd_sum +/- old */
enum { S_A9, S_53, S_53B, S_A9B, S_D3, S_BF, S_7F, S_3F, S_FF, S_FFB, S_BFB, S_3FB, S_34, S_29, S_D3B, S_13, S_7FB, S_30, S_93 };
static const Slope slopes[] = {
  [S_A9]  = { 0x55, 0xA9, 1, 0, 0, 0 },                 /* F:E9B2 */
  [S_53]  = { 0x2A, 0x53, 1, 0, 0, 0 },                 /* F:E9D7 */
  [S_53B] = { 0xAA, 0x53, 0xEA, 0xFF, -1, 0x54 },       /* F:E9FA: one step off for $EA-$FF */
  [S_A9B] = { 0xD5, 0xA9, 0x00, 0x14, -1, 0xAA },       /* F:EA2B: one step off for $00-$14 */
  [S_D3]  = { 0x6A, 0xD3, 1, 0, 0, 0 },                 /* F:EA57 */
  [S_BF]  = { 0xE0, 0xBF, 0x00, 0x1F, +1, 0xA0 },       /* F:EA7C: turns the wrong way for $00-$1F */
  [S_7F]  = { 0x40, 0x7F, 1, 0, 0, 0 },                 /* F:EAAD  floor */
  [S_3F]  = { 0x20, 0x3F, 1, 0, 0, 0 },                 /* F:EAD2 */
  [S_FF]  = { 0x80, 0xFF, 1, 0, 0, 0 },                 /* F:EAF8  wall on the left */
  [S_FFB] = { 0x00, 0xFF, 1, 0, 0, 0 },                 /* F:EB15  wall on the right */
  [S_BFB] = { 0x60, 0xBF, 1, 0, 0, 0 },                 /* F:EB31 */
  [S_3FB] = { 0xA0, 0x3F, 1, 0, 0, 0 },                 /* F:EB57 */
  [S_34]  = { 0x15, 0x34, 0x15, 0x54, -1, 0x1F },       /* F:EB88: two different slopes in one */
  [S_29]  = { 0x95, 0x29, 1, 0, 0, 0 },                 /* 1:C33C */
  [S_D3B] = { 0xEA, 0xD3, 0x00, 0x29, +1, 0xAC },       /* 1:C52D: turns the wrong way for $00-$29 */
  [S_13]  = { 0x8A, 0x13, 0xCA, 0xFF, -1, 0x14 },       /* 1:C572: one step off for $CA-$FF */
  [S_7FB] = { 0xC0, 0x7F, 1, 0, 0, 0 },                 /* 0:B4C5  ceiling */
  [S_30]  = { 0x11, 0x30, 0x11, 0x50, -1, 0x19 },       /* F:F214: two different slopes in one */
  [S_93]  = { 0xCA, 0x93, 0x00, 0x09, -1, 0x98 },       /* F:F271: five steps off for $00-$09 */
};
typedef struct { bool turned; u8 angle; } Mirror;
static Mirror Reflect(int b, int slope) {
  const Slope *s = &slopes[slope]; u8 a = BallAngle[b];
  if ((u8)(a - s->first) >= 0x80) return (Mirror){ false, a };
  if (a >= s->odd_from && a <= s->odd_to) return (Mirror){ true, (u8)(s->odd_sum + s->odd_sign * a) };
  return (Mirror){ true, (u8)(s->sum - a) };
}
/* F:EBDC. The velocity is computed again even if the angle stays: the bounce has taken some speed. */
static void Apply(int b, Mirror m) { if (m.turned) BallAngle[b] = m.angle; AngleToVelocity(b); }
static void SetAngle(int b, u8 angle) { BallAngle[b] = angle; AngleToVelocity(b); }
static void Bounce(int b, int slope) { Apply(b, Reflect(b, slope)); }

/* ---- what slopes do besides ------------------------------------------------------------------------------------- */
static void StopSideways(int b) { set16(BallVXLo, BallVXHi, b, 0); }
/* 1:C1CD, 1:D9A7. On a slope that carries the ball: if it still falls, it hops up again a little slower, or lies still. */
static void SettleOnSlope(int b) {
  BallYSub[b] = 0;
  if (WallType == 0x27 || BallUp[b]) return;
  u16 v = get16(BallVYLo, BallVYHi, b);
  BallUp[b] = v >= 0x20;
  set16(BallVYLo, BallVYHi, b, v >= 0x20 ? v - 0x20 : 0);
}
static void FallFromCeiling(int b) { BallUp[b] = 0; BallYSub[b] = 0xFF; }                          /* 1:D9D2 */
static void SlopeRight(int b, u8 n) { RollRight(b, n); SettleOnSlope(b); }
static void SlopeLeft(int b, u8 n) { RollLeft(b, n); SettleOnSlope(b); }
static u8 AddClamped(u8 v, u8 n) { return v + n > 255 ? 255 : v + n; }
static void SlowDown(int b, u8 n) { BallSpeed[b] = BallSpeed[b] >= n ? BallSpeed[b] - n : 0; }

/* 0:B564. A bumper: speed + $20, the angle off by 1 to 4 steps at random, 500 points unless tilted. */
static void Bumper(int b, Mirror m, u8 which) {
  BumperHit = which;
  if (!(TiltLeft & 0x80)) WallSound = 0x0A;
  BallSpeed[b] = AddClamped(BallSpeed[b], 0x20);
  m.angle = (u8)(m.angle + rom8(0, 0xB591 + (NextRandom() & 7)));
  Apply(b, m);
  if (!(TiltLeft & 0x80)) { BumperTimer = 4; AddScore(2, 5); }
}
/* 1:C206. A slingshot: throws the ball in a fixed direction if it was hit twice in a row, and always speeds it up.
 * Bug of the original: how much is looked up with $79, the address of the text line on the display, instead of the ball's
 * height ($78). The index lies behind the 28 entries of the table, so bytes of program code become the ball's speed. */
static void Slingshot(int b, u8 throw_angle) {
  if (++SaverHits[b] >= 2) { BallAngle[b] = throw_angle; BallSpeed[b] |= 0x10; }
  WallSound = 0x16;
  AddScore(3, 10);
  BallSpeed[b] = AddClamped(BallSpeed[b], rom8(1, 0xC243 + (u8)(ram[0x79] - 0xB8)) >> 2);
}
/* 1:C2EE. A ball that is about to wedge in the middle of the table is thrown out. */
static void AvoidWedge(int b, u8 angle) {
  if (BallY[b] >= 0x88 && BallY[b] < 0x98 && BallX[b] >= 0x68 && BallX[b] < 0x88 && BallUp[b] == 1) SetAngle(b, angle);
}

/* ---- moving along x or y alone, for ramps and lanes --------------------------------------------------------------- */
static void ToStartY(int b) { BallYSub[b] = StartYSub[b]; BallY[b] = StartY[b]; BallPage[b] = StartPage[b]; }
static void ToStart(int b) { BallXSub[b] = StartXSub[b]; BallX[b] = StartX[b]; ToStartY(b); }      /* F:F3A4 */
static void MoveY(int b) {                                                                          /* 1:D8E9 */
  int y = BallPage[b] << 16 | BallY[b] << 8 | BallYSub[b], v = get16(BallVYLo, BallVYHi, b);
  y += BallUp[b] ? -v : v;
  BallYSub[b] = (u8)y; BallY[b] = (u8)(y >> 8); BallPage[b] = (u8)(y >> 16);
}
static void MoveX(int b) {                                                                          /* 1:D926 */
  u16 v = get16(BallVXLo, BallVXHi, b), x = get16(BallXSub, BallX, b);
  set16(BallXSub, BallX, b, BallLeft[b] ? x - v : x + v);
}

/* ---- ramp mouths -------------------------------------------------------------------------------------------------- */
static void EnterLeftRamp(int b, u8 pos) { PathLeftRamp[b]--; SetRailPos(b, pos); RailVelFromSpeed(b); }          /* F:F476 */
static void LeftRampMouth(int b) {                                                                  /* F:F469 */
  if ((ram[0xE8] & 0x80) && RampGuardBlocks()) { RailVelFromSpeed(b); LeaveRail(b, 0x70); return; }
  EnterLeftRamp(b, 0);
}
static void EnterFreeway(int b) {                                                                   /* F:F3C7 */
  PathJail[b]++; SetRailPos(b, 0); RailVelFromSpeed(b); PushSpinner(b, 1);
}
/* Types $1A and $46: the walls beside a ramp mouth. High enough the ball goes in, lower it is put back on the edge. */
static void LeftRampSide(int b) {                                                                   /* 1:C4D3 */
  ToStart(b); MoveY(b);
  u8 y = BallY[b];
  if (y < 0x6C) { LeftRampMouth(b); return; }
  if (y > 0x82) y = 0x82;
  BallX[b] = rom8(1, 0xC49C + y); BallXSub[b] = 0xFF;
  u8 a = Reflect(b, S_D3).angle;
  SetAngle(b, a < 0x55 ? a : BallUp[b] ? 0xEA : 0x6A);
}
static void RightRampSide(int b) {                                                                  /* F:F35F */
  ToStart(b); MoveY(b);
  u8 y = BallY[b];
  if (y < 0x40) { EnterFreeway(b); return; }
  if (y > 0x4F) y = 0x4F;
  BallX[b] = rom8(15, 0xF354 + y); BallXSub[b] = 0;
  u8 a = Reflect(b, S_30).angle;
  SetAngle(b, a >= 0xAA ? a : BallUp[b] ? 0x11 : 0x91);
}

/* ---- inlane tips --------------------------------------------------------------------------------------------------
 * Types $19 and $45: the ends of the inlane rails. A ball that rolls exactly over the edge is thrown up, up to four times. */
static bool TipThrows(int b, int angles) {
  u8 angle = romp(0, angles + CornerBounces[b]);
  BallSpeed[b] = (u8)((BallSpeed[b] + 3) << 4);
  SetAngle(b, angle);
  return true;
}
static bool CountTip(int b) { if (CornerBounces[b] == 4) return false; CornerBounces[b]++; return true; }          /* 1:C478 */
static Mirror HalfMirror(int b, u8 first, u8 sum) {
  u8 a = BallAngle[b]; bool in = (u8)(a - first) < 0x80;
  return (Mirror){ in, in ? (u8)(sum - a) : a };
}
static void LeftTip(int b) {                                                                        /* 1:C43E */
  if (!(CountTip(b) && !BallLeft[b] && BallY[b] == 0xE4 && BallX[b] == 0x58 && StartX[b] < 0x59 && TipThrows(b, 0xC474)))
    Apply(b, HalfMirror(b, 0x39, 0x71));
  if (BallY[b] & 0x80) { if (BallX[b] != 0x58) SlopeLeft(b, 0x12); }
  else if (BallSpeed[b] < 0x0C) SlopeLeft(b, 0x50);
}
static void RightTip(int b) {                                                                       /* F:F2F7 */
  if (CountTip(b) && BallLeft[b] && BallY[b] == 0xE4 && BallX[b] == 0x97 && StartX[b] >= 0x97) {
    TipThrows(b, 0xF31F);                                      /* goes on in the left tip's code */
    if (BallY[b] & 0x80) { if (BallX[b] != 0x58) SlopeLeft(b, 0x12); }
    else if (BallSpeed[b] < 0x0C) SlopeLeft(b, 0x50);
    return;
  }
  Apply(b, HalfMirror(b, 0x47, 0x8D));
  if (BallX[b] != 0x97) SlopeRight(b, 0x12);
}

/* ---- inlanes and flippers as slopes (types $56-$59) ----------------------------------------------------------------
 * A ball that rolls on a rail or a resting flipper is not bounced: it is put on the line, moved sideways and kept there. */
static bool StillBouncing(int b, bool moved) {                                                      /* F:F7D6 */
  if (moved && BallVYHi[b]) { WasFree[b] = 1; return true; }
  WallSound = 0;
  return false;
}
/* F:F62B. On the line at height y. At the end of the flipper (`edge`) it drops off slowly. */
static void RollOnLine(int b, u8 y, bool edge, bool to_left) {
  BallY[b] = y; BallPage[b] = 1; BallYSub[b] = 0; BallUp[b] = 0;
  if (edge) { set16(BallVXLo, BallVXHi, b, 0x0040); set16(BallVYLo, BallVYHi, b, 0x0040); }
  else set16(BallVYLo, BallVYHi, b, 0x0400);
  if (to_left) RollLeft(b, BallLeft[b] ? 0x0C : 0x14); else RollRight(b, BallLeft[b] ? 0x14 : 0x0C);
  if (BallVXHi[b] >= 3) set16(BallVXLo, BallVXHi, b, 0x0300);
}
/* F:F747. Rolled into the side wall: the sideways speed, less $64, becomes speed upwards. */
static void ClimbSideWall(int b, u8 x, u8 y) {
  u16 v = get16(BallVXLo, BallVXHi, b);
  BallX[b] = x; BallY[b] = y; BallUp[b] = 1;
  set16(BallVYLo, BallVYHi, b, v >= 0x64 ? v - 0x64 : 0);
  StopSideways(b);
}
static int FlipperRow(int side) { u8 f = FlipLeftRight[side]; return rom8(15, 0xF12A + ((f & 0x80 ? 0 : f) >> 1)); }
static void Slope0(int b) { Bounce(b, S_A9); SlopeRight(b, 0x28); }                                 /* 1:C1C4 */
static void Slope1(int b) { Bounce(b, S_53); SlopeLeft(b, 0x28); }                                  /* 1:C1D5 */
static void LeftOutlaneFloor(int b, bool moved) {                                                   /* F:F606 */
  if (StillBouncing(b, moved)) { Slope0(b); return; }
  ToStart(b); MoveX(b);
  if (BallX[b] < 0x2E) ClimbSideWall(b, 0x2E, 0xE0); else RollOnLine(b, rom8(15, 0xF66A + BallX[b]), false, false);
}
static void LeftInlaneFloor(int b, bool moved) {                                                    /* F:F6DA */
  if (StillBouncing(b, moved)) { Slope0(b); return; }
  ToStart(b); MoveX(b);
  u8 x = BallX[b];
  if (x < 0x3B) ClimbSideWall(b, 0x3B, 0xD3);
  else if (x < 0x58) RollOnLine(b, rom8(15, 0xF6EF + x), false, false);
  else if (x < 0x70) RollOnLine(b, rom8(15, 0xF0D5 + (u8)(FlipperRow(0) + x)), false, false);
  else RollOnLine(b, (u8)(x - 0x70 + 0xF4), true, false);
}
static void RightOutlaneFloor(int b, bool moved) {                                                  /* F:F774 */
  if (StillBouncing(b, moved)) { Slope1(b); return; }
  ToStart(b); MoveX(b);
  if (BallX[b] >= 0xC2) ClimbSideWall(b, 0xC1, 0xE1); else RollOnLine(b, rom8(15, 0xF714 + BallX[b]), false, true);
}
static void RightInlaneFloor(int b, bool moved) {                                                   /* F:F7E8 */
  if (StillBouncing(b, moved)) { Slope1(b); return; }
  ToStart(b); MoveX(b);
  u8 x = BallX[b];
  if (x >= 0xB5) ClimbSideWall(b, 0xB4, 0xD3);
  else if (x >= 0x98) RollOnLine(b, rom8(15, 0xF7A7 + x), false, true);
  else if (x >= 0x80) RollOnLine(b, rom8(15, 0xF12D + (u8)(0x97 - x + FlipperRow(1))), false, true);
  else RollOnLine(b, (u8)(0x7F - x + 0xF4), true, true);
}

/* ---- outlane posts ------------------------------------------------------------------------------------------------
 * F:F5A7. Types $54 and $55, the posts between inlane and outlane. The game cheats a little for the player and against:
 * the post can pull the ball into the outlane, where the kickback waits. True: the ball was taken. */
static bool PostPullsIn(int b, u8 x) {
  if (BallUp[b]) return false;
  if (!BallVXHi[b]) {
    bool sure = x == 0x2E ? !(LanePost && KickbackUsed) : (ram[0x9B] & 0xC0) != 0;
    if (!sure) {
      if (x != 0x2E && (Random[1] & 0x80)) return false;
      if (Phase >= 5 || (BallVXLo[b] & 0x80) || !BallVYHi[b]) return false;
    }
  } else if (!BallVYHi[b]) return false;
  BallX[b] = (BallX[b] & 1) | x; BallY[b] = 0xB9; StopSideways(b);
  return true;
}
static void FloorLeft(int b) { Bounce(b, S_7F); SlopeLeft(b, 0x28); }                               /* 1:C29B */
static void FloorRight(int b) { Bounce(b, S_7F); SlopeRight(b, 0x28); }                             /* 1:C2C5 */
static void WallAndStop(int b, int slope) { Bounce(b, slope); StopSideways(b); }

/* F:F1C4, type $35 */
static void LaneGuide(int b) {
  u8 a = BallAngle[b] = Reflect(b, S_30).angle;
  if (a < 0x51 || a >= 0xD1) {
    SlowDown(b, 4);
    if (BallSpeed[b]) {
      a = (u8)(a + 0x10);
      SetAngle(b, a < 0x10 || a >= 0xD1 ? a : 0x0F);
      return;
    }
    a = 0x94;
  } else if (a < 0xB1) a = 0x94;
  SetAngle(b, a);
  BallX[b]--; BallXSub[b] = 0;
}
/* 0:B414, type $20: a rubber that spreads the ball by up to 8 steps */
static void Rubber(int b) {
  Mirror m = Reflect(b, S_FF);
  int spread = (u8)((Random[1] & 7) ^ (m.angle >= 0x40 ? 0xFF : 0)) + 1;
  m.angle = (u8)(m.angle + (u8)spread + (spread >> 8));       /* the carry of the first sum goes into the second */
  Apply(b, m);
}
/* F:F54B, type $51: the thing in the middle of the lower table (object 2). It takes the ball in unless it is in state $22. */
static void HitObject2(int b) {
  if (ram[0x67D] == 0x22) { Bounce(b, S_7FB); return; }
  ToStartY(b); PathCrash[b]++; ram[0xD3] = 0x14;
  u16 y = (u16)(get16(BallYSub, BallY, b) - get16(BallVYLo, BallVYHi, b));
  BallYSub[b] = (u8)y; BallY[b] = y >> 8 < 0x84 ? 0x84 : y >> 8;
}
/* F:F4F1, type $4E: the hole of the locks */
static void LockHole(int b) {
  if (!MultiReady) { RailVelFromSpeed(b); LeaveRail(b, 0x50); return; }
  PathLock[b]++;
  if (b == PlungedBall) { PlungedBall = 0xFF; SlowDown(b, PlungePower); }
  SetRailPos(b, 0); RailVelFromSpeed(b);
}

/* 1:C09A. `type` is the handler; WallType keeps the number from the map (it differs for type $27). */
static void Dispatch(int b, u8 type) {
  bool moved = WasFree[b], rolling = type >= 0x56 && type <= 0x59;
  BounceSeen[b] = 1;
  if (!moved) {                                                /* touched again without a free pixel in between */
    set16(BallVYLo, BallVYHi, b, 0);
    if (type == 0x19 || type == 0x45) {                        /* stuck on an inlane tip: out, six times as fast */
      BallAngle[b] = type == 0x19 ? 0x2A : 0xD5;
      u8 s = BallSpeed[b] < 2 ? 0 : (u8)(BallSpeed[b] * 2);
      BallSpeed[b] = (u8)(s * 2 + s + (s >> 7));               /* + the bit that fell out of the shift */
    } else if (!rolling) StopSideways(b);
  }
  WasFree[b] = !rolling;
  switch (type) {
    case 0x00: Slope0(b); break;
    case 0x01: case 0x2F: case 0x3D: case 0x41: Slope1(b); break;
    case 0x02: case 0x0F: Bounce(b, S_53B); FallFromCeiling(b); break;
    case 0x03: Bounce(b, S_A9B); FallFromCeiling(b); break;
    case 0x10: { Mirror m = Reflect(b, S_A9B); Apply(b, m); if (m.turned) FallFromCeiling(b); break; }
    case 0x04: { Slingshot(b, 0x2A); Mirror m = Reflect(b, S_D3); SetAngle(b, m.turned ? m.angle : 0x2A); RollRight(b, 0x50); break; }
    case 0x05: { Slingshot(b, 0x38); Mirror m = HalfMirror(b, 0x78, 0xF1); SetAngle(b, m.turned ? m.angle : 0x55); RollRight(b, 0x50); break; }
    case 0x16: { Slingshot(b, 0xD5); Mirror m = Reflect(b, S_34); SetAngle(b, m.turned ? m.angle : 0xD5); RollLeft(b, 0x50); break; }
    case 0x17: { Slingshot(b, 0xC8); Mirror m = HalfMirror(b, 0x08, 0x0F); SetAngle(b, m.turned ? m.angle : 0xD5); RollLeft(b, 0x50); break; }
    case 0x06: Bounce(b, S_BF); break;
    case 0x07: FloorLeft(b); break;
    case 0x08: case 0x30: Bounce(b, type == 0x08 ? S_3F : S_34); SlopeLeft(b, 0x50); break;
    case 0x09: Bounce(b, S_FF); break;
    case 0x0A: WallAndStop(b, S_FFB); break;
    case 0x0B: FloorRight(b); break;
    case 0x0C: case 0x22: Bounce(b, S_BFB); SlopeRight(b, 0x50); break;
    case 0x0D: WallAndStop(b, S_FF); break;
    case 0x0E: AvoidWedge(b, 0x2A); Bounce(b, S_3FB); break;
    case 0x11: AvoidWedge(b, 0xD5); Bounce(b, S_BF); break;
    case 0x12: SetAngle(b, 0xA5); break;
    case 0x13: case 0x3C: Bounce(b, S_29); break;
    case 0x14: case 0x5C: if (type == 0x14) BallSpeed[b] += 0x14; Bounce(b, S_FFB); break;
    case 0x15: Bounce(b, S_3FB); break;
    case 0x18: Slope0(b); break;
    case 0x19: LeftTip(b); break;
    case 0x1A: LeftRampSide(b); break;
    case 0x1B: case 0x33: case 0x34: Bounce(b, S_D3B); break;
    case 0x1C: {                                               /* 1:C55E: flattens steep bounces */
      Mirror m = Reflect(b, S_13);
      m.angle = (u8)(m.angle < 0x20 ? m.angle + 0x14 : m.angle < 0x80 ? m.angle : m.angle - 0x13);
      Apply(b, m); break; }
    case 0x1D: Bounce(b, S_A9B); break;
    case 0x1E: Bounce(b, S_A9); BallXSub[b] = 0xFF; SettleOnSlope(b); break;
    case 0x1F: case 0x21: case 0x23: Bounce(b, S_7FB); break;
    case 0x20: Rubber(b); break;
    case 0x24: Bumper(b, Reflect(b, S_3F), 1); break;          /* the round bumpers: one type for each slope of the circle */
    case 0x25: Bumper(b, Reflect(b, S_53), 1); break;
    case 0x26: Bumper(b, Reflect(b, S_7F), 1); break;
    case 0x28: Bumper(b, Reflect(b, S_A9), 1); break;
    case 0x29: Bumper(b, Reflect(b, S_BFB), 1); break;
    case 0x2A: Bumper(b, Reflect(b, S_FFB), 1); break;
    case 0x2B: Bumper(b, Reflect(b, S_BF), 1); break;
    case 0x2C: Bumper(b, Reflect(b, S_FF), 1); break;
    case 0x2D: Bumper(b, Reflect(b, S_3FB), 1); break;
    case 0x2E: Bumper(b, Reflect(b, S_A9B), 1); break;
    case 0x31: Bumper(b, Reflect(b, S_7FB), 1); break;
    case 0x32: Bumper(b, Reflect(b, S_53B), 1); break;
    case 0x36: Bumper(b, Reflect(b, S_3F), 4); break;
    case 0x37: Bumper(b, Reflect(b, S_53), 4); break;
    case 0x38: Bumper(b, Reflect(b, S_7F), 4); break;
    case 0x39: Bumper(b, Reflect(b, S_A9), 4); break;
    case 0x3A: Bumper(b, Reflect(b, S_BFB), 4); break;
    case 0x3E: Bumper(b, Reflect(b, S_53), 2); break;
    case 0x3F: Bumper(b, Reflect(b, S_3F), 2); break;
    case 0x40: { Mirror m = Reflect(b, S_7F); if (m.turned && m.angle >= 0xD5) m.angle -= 5; Bumper(b, m, 2); break; }
    case 0x42: Bumper(b, Reflect(b, S_D3B), 2); break;
    case 0x43: Bumper(b, Reflect(b, S_A9B), 2); break;
    case 0x27: Dispatch(b, rom8(0, 0xB513 + (u8)((u8)(HitPixelYFull << 3) | (u8)(HitPixelXFull - 0x74)))); break;  /* 0:B4FE: a wall for each pixel */
    case 0x35: LaneGuide(b); break;
    case 0x3B: Bounce(b, BallX[b] >= 0x88 && BallAngle[b] < 0x15 ? S_7FB : S_93); break;
    case 0x44: case 0x48: Bounce(b, S_53B); break;
    case 0x45: RightTip(b); break;
    case 0x46: RightRampSide(b); break;
    case 0x47: EnterFreeway(b); break;
    case 0x49:                                                 /* F:F402: right ramp */
      if ((ram[0xE8] & 1) && RampGuardBlocks()) { RailVelFromSpeed(b); LeaveRail(b, 0x95); break; }
      PathRightRamp[b]--; SetRailPos(b, 0); RailVelFromSpeed(b); break;
    case 0x4A: Bounce(b, S_D3); SlopeRight(b, 0x50); break;
    case 0x4B: LeftRampMouth(b); break;
    case 0x4C:                                                 /* F:F4A8: the left ramp from its far end */
      if (LoopTimer && LoopSide) { LoopTimer = 0; RampShot[1] = 0x8C; }
      EnterLeftRamp(b, 0x71); NegateRailVel(b); break;
    case 0x4D:                                                 /* F:F4D4: the right ramp from its far end */
      if (LoopTimer && !LoopSide) { LoopTimer = 0; RampShot[0] = 0x8C; }
      PathRightRamp[b]--; SetRailPos(b, 0x55); RailVelFromSpeed(b); NegateRailVel(b); break;
    case 0x4E: LockHole(b); break;
    case 0x4F: { u8 a = Reflect(b, S_7FB).angle; SetAngle(b, a < 0x80 ? a : 0xC0); break; }
    case 0x50: { u8 a = Reflect(b, S_7FB).angle; SetAngle(b, a >= 0x80 ? a : 0x40); break; }
    case 0x51: HitObject2(b); break;
    case 0x52:                                                 /* F:F576: which way the left post lets the ball roll */
      if (NudgesLeft < 3 && !(LanePost && (LanePost--, KickbackUsed))) FloorLeft(b); else FloorRight(b);
      break;
    case 0x53: Bounce(b, S_D3); RollRight(b, 0x50); break;
    case 0x54: if (BallY[b] >= 0xB9) WallAndStop(b, S_FF); else if (!PostPullsIn(b, 0x2E)) FloorRight(b); break;
    case 0x55: if (BallY[b] >= 0xB9) WallAndStop(b, S_FFB); else if (!PostPullsIn(b, 0xC0)) FloorLeft(b); break;
    case 0x56: LeftOutlaneFloor(b, moved); break;
    case 0x57: LeftInlaneFloor(b, moved); break;
    case 0x58: RightOutlaneFloor(b, moved); break;
    case 0x59: RightInlaneFloor(b, moved); break;
    case 0x5B: BallSpeed[b] += 0x14; Bounce(b, S_FF); break;
    default: break;                                            /* $5A, $5D-$5F: nothing */
  }
}
void HitWallType(int b, u8 type) { WallType = type; Dispatch(b, type); }                            /* 1:C097 */

/* E:89B9. Five groups of targets, found by the ball's position. (No look at BallPage: the lower table has none there.) */
static int HitTargets(int b) {
  u8 x = BallX[b], y = BallY[b];
  for (int t = 4; t >= 0; t--) {
    if (x < rom8(14, 0x89E6 + t) || x >= rom8(14, 0x89EB + t) || y < rom8(14, 0x89F0 + t) || y >= rom8(14, 0x89F5 + t)) continue;
    switch (t) {
      case 0: HitLight(rom8(14, 0x89C0 + y), 0); break;
      case 1: HitLight(rom8(14, 0x89D3 + x), 1); break;
      case 2: HitLight(rom8(14, 0x8A52 + y), 2); break;
      case 3: return HitGearTarget(rom8(14, 0x8A1F + y));
      case 4: return HitGearTarget(rom8(14, 0x8A3C + y));
    }
    return -1;
  }
  return -1;
}
/* 1:C007 and E:8971. Velocity to polar, look up the wall, lose some speed to it, bounce, see what else was hit. */
int BounceOffWall(int b, int quadrant) {
  BallAngle[b] = VelocityAngle(b);
  VelocityToSpeed(b);
  int map = rom8(6, 0xA001) | rom8(6, 0xA002) << 8;             /* the operand of the jump at the head of bank 6 */
  u8 type = romp(6, map + HitTile[b] * 4 + quadrant);
  SlowDown(b, rom8(1, 0xC03A + type));
  HitWallType(b, type);
  b = CurBall;
  FreeStuckBall(b);
  return HitTargets(b);
}
