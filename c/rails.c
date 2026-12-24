/* Ramps, the plunger lane, locks and kickouts are not simulated. On them the ball is a bead on a string: a position along
 * a list of (x, y) points and a speed along it. 14 paths; path n has at bank 0
 *   $BABE/$BACC list of x   $BADA/$BAE8 list of y   $BAF6 slope   $BB04 length   $BB12/$BB20 far end   $BB2E/$BB3C near end */
#include "game.h"

static u16 RailVel(int b) { return get16(RailVelLo, RailVelHi, b); }
static void SetRailVel(int b, u16 v) { set16(RailVelLo, RailVelHi, b, v); }

void SetRailPos(int b, u8 pos) { RailPos[b] = pos; RailPosSub[b] = 0; }                             /* 0:B966 */
void RailVelFromSpeed(int b) { SetRailVel(b, (u16)(BallSpeed[b] * 2)); }                            /* F:F47C */
void NegateRailVel(int b) { SetRailVel(b, (u16)-RailVel(b)); }                                      /* F:F4BE */

/* 0:B982. Back on the open table, in the direction `angle`; no faster than $1FF. */
void LeaveRail(int b, u8 angle) {
  BallAngle[b] = angle;
  if (RailVelHi[b] & 0x80) NegateRailVel(b);
  u8 hi = RailVelHi[b];
  if (hi >= 2) { RailVelLo[b] = 0xFF; hi = 1; }
  BallSpeed[b] = (u8)((hi & 1) << 7 | RailVelLo[b] >> 1);
  AngleToVelocity(b);
}
/* F:F3D4. The ball turns a spinner as it passes: 1/64 of ... four times its speed, against the spinner's direction. */
void PushSpinner(int b, int s) {
  u16 v = (u16)(get16(SpinnerVelLo, SpinnerVelHi, s) - (RailVel(b) << 2));
  set16(SpinnerVelLo, SpinnerVelHi, s, v);
}
/* F:F421. Object 2 in state $12 stands in the way of the ramps. The first ball pushes it, then it goes. */
bool RampGuardBlocks(void) {
  int b = CurBall;
  if (ram[0x67D] != 0x12) return false;
  if (!ram[0x681]) return false;
  if (PathLeftRamp[b] && PathRightRamp[b] && !(ram[0x69F] & 3)) { ram[0x69F] |= 3; return true; }
  ram[0x69F] &= 0x80; ram[0x681] = 0; ram[0x67D] = 0x13;
  SoundCh3 = 0x0E;
  return false;
}

/* 0:B7ED. A ramp counts if the ball comes through its lit part while the lamp is still on. */
static void CountRamp(int b, int path) {
  u8 *lamp = &RampShot[path - 7];
  if (!*lamp || *lamp >= 0x8D || RailPos[b] >= rom8(0, 0xBC80 + path) || RailPos[b] < rom8(0, 0xBC82 + path)) return;
  if (RampCount != 5) RampCount++;
  u8 lit = ExtraBallLights;
  if (lit != 5) ExtraBallLights++;
  if (lit == 4) { ram[0xD4] = 0; ExtraLit = 0; }
  *lamp = 0xA0;
  ShowMessage(0x0B);
  AddScore(1, rom8(0, 0xB837 + ExtraBallLights));
  AddScore(2, rom8(0, 0xB83D + ExtraBallLights));
}
static bool OnSpinner(int path, u8 pos) { return pos >= rom8(0, 0xBD0A + path) && pos < rom8(0, 0xBD0C + path); }     /* 0:BD01 */

/* 0:B844. One of four steps per frame. -1 / +1: the near / the far end is reached. */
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
/* 0:B7B3 */
static int RailFrame(int b, int path) {
  int end = 0;
  for (int i = 0; i < 4 && !end; i++) {
    if (path != 7 && path != 8) { end = RailStep(b, path); continue; }
    bool before = OnSpinner(path, RailPos[b]);
    end = RailStep(b, path);
    if (!before && OnSpinner(path, RailPos[b])) PushSpinner(b, rom8(0, 0xBD0E + path));
    CountRamp(b, path);
  }
  return end;
}

/* ---- the ends ------------------------------------------------------------------------------------------------------ */
static void NextLockHole(void) { LockHoles = rom8(0, 0xBC8B + (u8)(LockHoles + 1)); }               /* 0:B761 */
static void EjectSound(void) { SoundCh3 = 0x16; SoundCh2 = 0x1E; }                                 /* 0:B922 */
/* 0:B8E4. The next ball comes to the plunger while this one stays locked. */
static void ServeAnother(void) { BallsToServe++; Phase++; ram[0xB8] = 1; }

/* 0:B907 */
static void LetGoAfterWait(int b, int hole) {
  if (!(--PathTimer[b] & 0x80)) return;
  PathLock[b]++; PathTimer[b] = 0; RailVelHi[b] = 0; LockDelay[hole] = 0;
  SetRailPos(b, 0); RailVelLo[b] = 0x80;
  EjectSound();
}
/* 0:B8BF, 0:B8BA. In a lock. What the locks do depends on the phase of the game. */
static void InLock(int b, int hole) {
  if (LockDelay[hole] == 1) { LetGoAfterWait(b, hole); return; }
  if (LockDelay[hole]) { LockDelay[hole]--; return; }
  if (PathFirst[b]) {
    PathFirst[b]--;
    if (Phase == 4) { Say(2); LocksOpen = 1; ServeAnother(); return; }
    if (Phase == 5) { ServeAnother(); return; }
  }
  if (Phase < 4) LetGoAfterWait(b, hole);
}
/* 0:B9BB. The far end of the freeway: the jail, which holds one ball. Gives the extra ball, or a locked ball. */
static void EnterJail(int b) {
  for (int o = 2; o >= 0; o--) if (!BallGone[o] && PathJail[o] == 1) { NegateRailVel(b); return; }
  PathJail[b]++;
  JailTimer = 0x32;
  if (ram[0xF9] & 0x80) ram[0xF9] &= 0x7F;
  if (!ExtraLit) { ShowMessage(0x0A); ExtraBalls++; ExtraLit++; JailTimer = 0x64; MusicWanted = 6; }
  if (LocksOpen || Phase != 4) return;
  JailOpen--;
  ShowMessage(0x0D);
  RepairFlippers();
  LocksOpen = 1; ServeAnother();
}
/* 0:BA0A */
static void InJail(int b) {
  if (!JailOpen || --JailTimer) return;
  LightNextTarget();
  PathJail[b]++;
  EjectSound();
  SetRailVel(b, 0x00C0);
  ScorePopup(5, 0x90, 0x50);
}
static void FarEnd(int b, int path) {
  switch (path) {
    case 0: {                                                  /* 0:B886: over the locks and on to the right ramp */
      PathLock[b]--; PathRightRamp[b]--;
      NextLockHole();
      u16 v = RailVel(b);
      SetRailVel(b, (u16)-(u16)(v - (v >> 2)));
      RailPos[b] = 0x2F; break; }
    case 1: InLock(b, 0); break;
    case 3: InLock(b, 1); break;
    case 2: PathLock[b] = 0xFF; LeaveRail(b, 0x70); break;     /* 0:B92D */
    case 4: PathLock[b] = 0xFF; LeaveRail(b, 0x95); break;     /* 0:B937 */
    case 5:                                                    /* 0:B941: out of the plunger lane, the ball is in play */
      DialAnimation = 1; DialFrame = 0x17;
      if (!(Celebration & 0x80)) Celebration++;
      PathPlunger[b]++; LeaveRail(b, 0xD7); break;
    case 6: PathLaneExit[b]++; PathPlunger[b]--; RailVelLo[b] = 0; SetRailPos(b, 0x0C); break;      /* 0:B959 */
    case 7:                                                    /* 0:B96F: left ramp made */
      PathLeftRamp[b]++; LoopSide = 0; LoopTimer = 0x3C; NoGravity[b] = 0x14; LeaveRail(b, 0x40); break;
    case 8:                                                    /* 0:B9AD: right ramp made */
      PathRightRamp[b]++; LoopSide = 1; LoopTimer = 0x3C; NoGravity[b] = 0x14; LeaveRail(b, 0xC0); break;
    case 9: EnterJail(b); break;
    case 10: InJail(b); break;
    case 11: PathJail[b] = 0xFF; PathRightRamp[b]--; RailVelLo[b] = 0x80; SetRailPos(b, 0x1E); NegateRailVel(b); break;
    case 12: case 13: PathKickout[b]++; BallXSub[b] = 0; BallYSub[b] = 0; break;                    /* 0:BA45 */
  }
}
/* rolled back to where it came in */
static void NearEnd(int b, int path) {
  switch (path) {
    case 0: PathLock[b]--; LeaveRail(b, 0x50); break;          /* 0:BA51 */
    case 5: {                                                  /* 0:BA59: fell back on the plunger, which swallows some */
      u16 v = (u16)-RailVel(b);
      SetRailVel(b, v >= 0x0180 ? v - 0x0180 : 0);
      SetRailPos(b, 0); break; }
    case 7: if (ram[0xE8] & 0x80) RampGuardBlocks(); PathLeftRamp[b]++; LeaveRail(b, 0x70); break;  /* 0:BA8C */
    case 8: if (ram[0xE8] & 1) RampGuardBlocks(); PathRightRamp[b]++; LeaveRail(b, 0x95); break;    /* 0:BA9D */
    case 9: PushSpinner(b, 1); PathJail[b] = 0xFF; LeaveRail(b, 0x95); break;                       /* 0:BAAE */
  }
}
static void PlaceOnRail(int b, int path, int end) {                                                /* 0:B76F */
  int xs = rom8(0, 0xBABE + path) | rom8(0, 0xBACC + path) << 8, ys = rom8(0, 0xBADA + path) | rom8(0, 0xBAE8 + path) << 8;
  BallX[b] = romp(0, xs + RailPos[b]); BallY[b] = romp(0, ys + RailPos[b]);
  if (end > 0) FarEnd(b, path); else if (end < 0) NearEnd(b, path);
}

/* 0:B5BA. A frame on a path. The slope is a constant for each path: + uphill, - downhill (path 0: up, then down). */
static void RailGravity(int b, int path) {
  s8 slope = (s8)rom8(0, 0xBAF6 + path);
  if (path == 0 && RailPos[b] >= 0x4D) slope = -1;
  u16 v = (u16)(RailVel(b) - slope);
  /* The limit of 4 steps looks at the byte without its sign: a ball that rolls backwards down a path is turned round
   * and shot forward at full speed. Kept; not seen in play. */
  if (slope < 0 && v >> 8 >= 4) v = 0x0400;
  SetRailVel(b, v);
}
/* 0:B648. A ball passes over the locks without one being open: the reward for the traffic lights. */
static void PassLocks(void) {
  LightNextTarget();
  if (!(LockHoles & 0x80)) {
    if (BonusX != 4) BonusX++;
    if (Phase < 4) {                                           /* 0:B6B1 */
      ShowMessage(4);
      ram[0xBB] = GearCount;
      AddScore(1, rom8(0, 0xBC8E + GearCount)); AddScore(2, rom8(0, 0xBC97 + ram[0xBB]));
      GearCount = 0;
      if (Phase == 3) {                                        /* ran the red light: the chase begins */
        Say(0); Phase++; LockHoles = 0xFF;
        if (ram[0xB1]) { LightLit[0] = LightLit[1] = LightLit[2] = 0; ram[0xB1]--; }
      }
    } else if (Phase < 7) {                                    /* 0:B698 */
      if (!ram[0xFD]) { ResetJackpot(); ram[0xFD]++; }
      ShowMessage(8); RepairFlippers(); Celebration = 1;
    } else if (Phase < 9) {                                    /* 0:B668: the jackpot */
      MessageForPlayer(); ShowMessage(0x16);
      Celebration = 2; Phase += 2;
      BallsLocked = 0; ram[0xE9] = 0; ram[0xFD] = 0;
      for (int i = 0; i < 4; i++) AddScore(i, Jackpot[i]);
    }
  }
}
/* 0:B727 */
static void AllLocked(void) { MultiReady = 0; PathTimer[0] = PathTimer[1] = PathTimer[2] = 0; StartLock(Phase); }
/* 0:B6EE. Falls into the open lock. */
static void FallIntoLock(int b, int hole) {
  SoundCh3 = 0x22;
  PathLock[b] = (u8)(hole * 2 + 1);
  SetRailPos(b, 0); SetRailVel(b, 0x0080);
  PathTimer[b] = 0x1E; PathFirst[b] = 1;
  if (Phase >= 9) {
    if (++BallsLocked == 2) {
      Celebration = 3; CelebrationTimer[0] = CelebrationTimer[1] = 5;
      ShowMessage(0x22);
      CelebrationStep = 0;
    }
    if (BallsLocked == 3) AllLocked();
  } else if (Phase == 6) { Phase++; MessageIdle = Player | 0x18; AllLocked(); }
  NextLockHole();
}
void RideRail(int b, int path) {
  RailGravity(b, path);
  if (path == 0 && (JailDoor || ram[0x5D6])) {
    int hole = 2;                                              /* 2 = the end of the row, beyond both locks */
    if (BallX[b] >= 0x68) hole = LockHoles & 0x80 ? BallX[b] >= 0x80 : LockHoles;
    u8 at = rom8(0, 0xBC84 + hole);
    if (RailPos[b] <= at) {
      int end = RailFrame(b, 0);
      if (RailPos[b] >= at) {
        if (hole == 2) PassLocks();
        else if (!(LockHoles & 0x80)) { FallIntoLock(b, hole); return; }
      }
      PlaceOnRail(b, path, end);
      return;
    }
  }
  int end = RailFrame(b, path);
  PlaceOnRail(b, path, end);
}
