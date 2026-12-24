/* E:94BC. One frame for all balls. A ball is either free - gravity, then a walk through the collision map - or one of its
 * Path... bytes says that something else moves it. Balls that hit a wall are bounced only after all have moved. */
#include "game.h"

static void Sub24(u8 *sub, u8 *lo, u8 *page, int b, int v) {
  int n = ((page ? page[b] : 0) << 16 | lo[b] << 8 | sub[b]) + v;
  sub[b] = (u8)n; lo[b] = (u8)(n >> 8); if (page) page[b] = (u8)(n >> 16);
}
static bool Active(const u8 *path, int b) { return !(path[b] & 0x80); }
static bool OnTable(int b, u8 from, u8 to) { return BallPage[b] == 1 && BallY[b] >= from && BallY[b] < to; }

/* 0:A1D0. Out of the left outlane's kickback, into the table on the other side, at one of five speeds. */
static void KickedAcross(int b) {
  BallX[b] = 0xBB; BallXSub[b] = 0; BallLeft[b] = 0; BallUp[b] = 1;
  PathKickout[b] = 0xFF;
  u8 r = Random[1] & 0x0C; if (r >= 5) r = 4;
  BallVXHi[b] = rom8(0, 0xA210 + r); BallVXLo[b] = rom8(0, 0xA20B + r);
  BallVYHi[b] = rom8(0, 0xA21A + r); BallVYLo[b] = rom8(0, 0xA215 + r);
}
/* E:9640. Kickback: state 0 or 2 up the lane on rails, then 1 or 3 straight across the table.
 * True: the ball flies. The original leaves this subroutine with a jump then, see UpdateBalls. */
static bool FlyKickout(int b) {
  switch (PathKickout[b]) {
    case 0: RideRail(b, 12); return false;
    case 2: RideRail(b, 13); return false;
    case 1:
      if (BallX[b] + 3 + (BallXSub[b] + 0x6B > 255) >= 0xBB) { BallXSub[b] += 0x6B; KickedAcross(b); return false; }
      Sub24(BallXSub, BallX, 0, b, 0x36B); Sub24(BallYSub, BallY, 0, b, -0x1EA);
      return true;
    default: {
      int x = (BallX[b] << 8 | BallXSub[b]) - 0x2BC;
      BallXSub[b] = (u8)x;
      if ((u8)(x >> 8) < 0x68) {
        set16(BallVXLo, BallVXHi, b, 0x0230); set16(BallVYLo, BallVYHi, b, 0x0230);
        BallLeft[b] = BallUp[b] = 1; PathKickout[b] = 0xFF;
        return false;
      }
      BallX[b] = (u8)(x >> 8); Sub24(BallYSub, BallY, 0, b, -0x2BC);
      return true; }
  }
}
/* E:95F1. A ball that vanishes (states 0, 1) or comes back flickering (2). True: it moves in this frame. */
static bool PlayEffect(int b) {
  if (PathEffect[b] != 2) {
    if (++EffectTimer[b] >= (PathEffect[b] ? 0x28 : 0x34)) DrainBall(b);
    return false;
  }
  if (!--EffectTimer[b]) PathEffect[b] = 0xFF;
  u8 t = EffectTimer[b], f = FrameCount;
  return t < 0x0A || (t < 0x14 ? (f & 3) != 0 : t < 0x1E ? f & 1 : (f & 3) == 0);
}
/* E:96CD */
static void MoveFreeBall(int b) {
  if (OnTable(b, 0xB9, 0xDE) && (BallX[b] < 0x30 || BallX[b] >= 0xC0)) set16(BallVXLo, BallVXHi, b, 0);   /* outlanes */
  OnRail[b] = 0;
  WalkBall(b);
  b = CurBall;
  if (OnTable(b, 0, 0xDC) && BallY[b] == StillY[b] && BallX[b] == StillX[b]) StillFrames[b]++;
  else { StillFrames[b] = 0; StillX[b] = BallX[b]; StillY[b] = BallY[b]; }
  if (BallPage[b] != 2 || BallY[b] < 0x0C) return;
  if ((ram[0x9B] & 8) && Phase < 5) {                           /* a saver between the flippers holds it once */
    ram[0x9B] &= 0xF7; HeldBall = (u8)b; PathTimer[b] = 0xB0; ShowMessage(0x23);
  } else DrainBall(b);
}
void PlaceBallAtPlunger(int b, u8 gone) {                     /* 3:D017 */
  BallGone[b] = gone;
  u8 *const zero[] = { BallYSub, BallXSub, BallVXLo, BallVXHi, BallVYLo, BallVYHi, BallLeft, BallUp, PathLaneExit, StuckBounces, SaverHits, StillFrames, RailPosSub, RailPos, RailVelHi, Unused43B, NoGravity, CornerBounces };
  u8 *const one[] = { BallPage, PathPlunger, OnRail, PathRightRamp, PathLeftRamp, PathFirst };
  u8 *const none[] = { PathLock, PathJail, PathEffect, CarriedBy, PathCarried, PathKickout, PathChopper, PathCrash, PathSink, PathJail2 };
  for (u32 i = 0; i < sizeof zero / sizeof *zero; i++) zero[i][b] = 0;
  for (u32 i = 0; i < sizeof one / sizeof *one; i++) one[i][b] = 1;
  for (u32 i = 0; i < sizeof none / sizeof *none; i++) none[i][b] = 0xFF;
  ram[0x571] = 0; ram[0xB8] = 1;
  BallY[b] = 0xF0; BallX[b] = 0xC5; BallScreenX[b] = 0xC2; RailVelLo[b] = 0xC0;
}
/* ---- balls that something holds ---- */
void EnterStage(void) { GameState = 0x40; ram[0xCA] = ram[0xCB] = 0; ram[0xC9] = 0x78; FrameCount = 0; }              /* 3:D0A0 */
/* 0:AE7D. The saver between the flippers shoots the ball back up. */
static void HoldBall(int b) {
  if (--PathTimer[b]) return;
  BallY[b] = 0x0A; BallX[b] = 0x78;
  BallVXHi[b] = BallXSub[b] = BallVYLo[b] = BallYSub[b] = 0;
  BallVYHi[b] = 4; BallVXLo[b] = 0x30;
  BallLeft[b] = NextRandom() & 1; BallUp[b] = 1;
  HeldBall = 0xFF;
  SoundCh3 = 0x16; SoundCh2 = 0x1E;
}
/* F:F09E. Back on the table */
static void LetGo(int b) {
  OnRail[b] = BallUp[b] = BallVXHi[b] = 0;
  BallVYHi[b] = 1; BallVXLo[b] = BallVYLo[b] = 0x80;
  BallLeft[b] = Random[1] >> 7;
  SoundCh3 = 0x16; SoundCh2 = 0x1E;
}
static void NextStageFrame(void) { ram[0xD3] = ((ram[0xD3] + 1) | 4) & 7; }
/* F:EFC2. Rolls to the jail door and through it, a pixel every fourth frame */
static void GoToJailDoor(int b) {
  NextStageFrame();
  if (FrameCount & 3) return;
  if (PathJail2[b]) {
    if (--BallY[b] == 0x8C) { InBonusStage++; DrainBall(b); }
    return;
  }
  bool there = BallY[b] == 0xA0;
  if (!there) { if (BallY[b] < 0xA0) BallY[b]++; else BallY[b]--; }
  if (BallX[b] < 0x78) BallX[b]++; else if (BallX[b] > 0x78) BallX[b]--; else if (there) PathJail2[b]++;
}
/* F:F020. Goes to the middle, then sinks into the table or comes up again. */
static void SinkIntoStage(int b) {
  NextStageFrame();
  u8 deep = PathSink[b], object = ram[0x67D];
  if (!deep) {
    bool there = BallX[b] == 0x78;
    if (BallX[b] < 0x78) BallX[b]++; else if (!there) BallX[b]--;
    if (BallY[b] < 0xC0) BallY[b]++; else if (BallY[b] > 0xC0) BallY[b]--; else if (there) PathSink[b]++;
  } else if (object == 0x20 || (object == 0x33 && ram[0x689])) {
    if (!--PathSink[b]) { PathSink[b] = 0xFF; LetGo(b); }
  } else {
    PathSink[b]++;
    if (deep == 0x5F) { InBonusStage++; DrainBall(b); }
  }
}
/* F:F087 */
static void CrashIntoStage(int b) {
  if (ram[0x67D] == 0x22) { if (!PathCrash[b]) { PathCrash[b] = 0xFF; LetGo(b); } return; }
  if (PathCrash[b] == 0x1F) { InBonusStage++; DrainBall(b); return; }
  int y = (BallY[b] << 8 | BallYSub[b]) - (BallVYHi[b] << 8 | BallVYLo[b]);
  BallYSub[b] = (u8)y; BallY[b] = (u8)(y >> 8) < 0x84 ? 0x84 : (u8)(y >> 8);
}
/* E:94FF. One ball. True: the ball flew in a kickout. */
static bool MoveBall(int b) {
  CurBall = (u8)b;
  OnRail[b] = 1; NoHit[b] = 1;
  if (BallGone[b]) return false;
  if (OnTable(b, 0, 0xB8)) CornerBounces[b] = 0;
  FreePos[0] = BallXSub[b]; FreePos[1] = BallX[b]; FreePos[2] = BallYSub[b]; FreePos[3] = BallY[b]; FreePos[4] = BallPage[b];
  GravityStep(b);
  bool flew = false;
  if (HeldBall == b) HoldBall(b);
  else if (Active(PathJail2, b)) GoToJailDoor(b);         /* the three ways into a bonus stage */
  else if (Active(PathSink, b)) SinkIntoStage(b);
  else if (Active(PathCrash, b)) CrashIntoStage(b);
  else if (Active(PathChopper, b)) ;
  else if (Active(PathKickout, b)) flew = FlyKickout(b);
  else if (Active(PathCarried, b) || Active(CarriedBy, b)) {    /* held by object n as long as it is in the right state */
    bool c = Active(PathCarried, b);
    if (ram[0x67B + (c ? PathCarried[b] : CarriedBy[b])] != (c ? 0x0A : 0x08)) PathCarried[b] = CarriedBy[b] = 0xFF;
  }
  else if (Active(PathEffect, b)) { if (PlayEffect(b)) { MoveFreeBall(b); return false; } }
  else if (!PathPlunger[b]) RideRail(b, 5);
  else if (!PathLaneExit[b]) RideRail(b, 6);
  else if (Active(PathLock, b)) RideRail(b, PathLock[b]);
  else if (Active(PathJail, b)) RideRail(b, 9 + PathJail[b]);
  else if (!PathRightRamp[b]) RideRail(b, 8);
  else if (!PathLeftRamp[b]) RideRail(b, 7);
  else { MoveFreeBall(b); return false; }
  StuckBounces[b] = 0;
  return flew;
}

/* 1:DAF5. Every other frame: two balls closer than 10 pixels fly apart along the line between them, both a little faster.
 * With three balls only one pair is looked at in a frame. */
static u8 Side(bool left, bool up, u8 q) { return left ? up ? 0xC0 | q : (u8)(0xBF - q) : up ? (u8)(0x3F - q) : 0x40 | q; }
/* True if they hit each other. */
bool CollideBalls(void) {
  int list[3], n = 0;
  for (int b = 2; b >= 0; b--) if (!BallGone[b] && !OnRail[b]) list[n++] = b;
  if (n < 2) return false;
  int p = list[0], q = list[1];
  if (n == 3) { q = rom8(1, 0xC964 + (BallOrder >> 1)); p = rom8(1, 0xC967 + (BallOrder >> 1)); }
  PairFirst = (u8)p; PairSecond = (u8)q;
  int dx = (BallX[p] << 8 | BallXSub[p]) - (BallX[q] << 8 | BallXSub[q]);
  int dy = (BallPage[p] << 16 | BallY[p] << 8 | BallYSub[p]) - (BallPage[q] << 16 | BallY[q] << 8 | BallYSub[q]);
  bool left = dx < 0, up = dy < 0;
  if (left) dx = -dx;
  if (up) dy = -dy;
  if (dy >> 16) return false;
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
}

/* 3:D28C. After a bounce: some wall types turn a direction round that must not stay; a ball that has stood still for 50
 * frames, or hits the same known corner twice, is thrown out diagonally. Then the sound of the bounce. */
static void ThrowDiagonally(int b, int way) {
  BallLeft[b] = rom8(3, 0xD41E + way); BallUp[b] = rom8(3, 0xD422 + way);
  set16(BallVXLo, BallVXHi, b, 0x0180); set16(BallVYLo, BallVYHi, b, 0x0180);
  BallXSub[b] = BallYSub[b] = 0x80;
}
void FreeStuckBall(int b) {
  u8 left = rom8(3, 0xD364 + WallType), up = rom8(3, 0xD3C1 + WallType);     /* negative = does not matter */
  bool l = left & 0x80 || BallLeft[b] == left, u = up & 0x80 || BallUp[b] == up;
  if (l && u) {
    if (!(left & 0x80)) BallLeft[b] ^= 1;
    if (!(up & 0x80)) BallUp[b] ^= 1;
  }
  if (StillFrames[b] >= 50) { ThrowDiagonally(b, NextRandom() & 3); return; }
  if (OnTable(b, 0x1E, 0xE8)) {
    int at = rom8(3, 0xD408 + BallY[b]);
    for (; at && rom8(3, 0xD4F0 + at); at += 2) {
      if (rom8(3, 0xD4F0 + at) != BallX[b]) continue;
      if (++StuckBounces[b] >= 2) ThrowDiagonally(b, rom8(3, 0xD4F1 + at));
      return;
    }
  }
  StuckBounces[b] = 0;
  if (WallSound) (&SoundCh0)[rom8(3, 0xD34F + (WallSound >> 1))] = WallSound;
}

/* E:9760-9923. Returns what the original has in X at its end, which matters only for the bug below. */
static int AfterMoving(void) {
  /* In a frame in which two balls collide, the camera and the balls' pictures stand still: the original leaves two levels
   * of subroutines at once there. */
  if ((FrameCount & 1) && CollideBalls()) return PairFirst;
  return FollowBall() ? -1 : -2;
}
/* E:94FD. Bug of the original: FlyKickout is called with JSR but goes on with JMP. Its return address stays on the stack, so
 * the end of this routine returns into its own middle: for each flying ball the camera moves once more, and a zero is
 * written 255 or 254 bytes behind StuckBounces, into the sound player's memory. */
static void MoveAllBalls(void) {
  int flying = 0, from = 3;
  for (;;) {
    for (int b = from - 1; b >= 0; b--) flying += MoveBall(b);
    from = AfterMoving();
    if (!flying) return;
    flying--;
    StuckBounces[(u8)from] = 0;
  }
}
void UpdateBalls(void) {
  if (LoopTimer) LoopTimer--;
  HitCount = 0;
  MoveAllBalls();
  if (!HitCount) return;
  if (HitCount == 1) {
    for (int b = 2; b >= 0; b--) if (!NoHit[b]) { CurBall = (u8)b; ResolveHit(b); return; }
    return;
  }
  /* Several balls hit something: one of them bounces, the others go back to where they began the frame and wait.
   * Bug of the original: the count is lost if the ball hits the lit gear target. The loop then goes on from a number that
   * has nothing to do with balls: a ball may bounce twice, and with 3-6 the bytes behind the three balls are treated as
   * one, so the "start position" of ball 3 goes into the x and the direction of ball 0. */
  for (int b = 2; b >= 0; b--) {
    CurBall = (u8)b;
    if (NoHit[b]) continue;
    if (BallOrder >> 1 == b) b = ResolveHit(b); else RestoreStartPosition(b);
  }
}
