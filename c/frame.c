/* 1:D35D. One frame of play, from top to bottom. All of the game runs inside the vertical-blank interrupt: E:8704 first
 * sends what the last frame has prepared to the picture unit, then comes this; the main program is an endless loop. */
#include "game.h"

static u8 T(int addr) { return rom8(1, (u16)addr); }
static bool InPlay(int b) { return !BallGone[b] && PathPlunger[b]; }                                /* F:FB5A */

/* 1:D379. B pushes the table one way and SELECT the other. A push moves the picture by a pixel, and the balls too.
 * Seven pushes of one kind within a second cost a warning; when those are used up, the game is tilted. */
void NudgeTable(void) {
  for (int i = 3; i >= 0; i--) if (LaneTimer[i]) LaneTimer[i]--;
  s8 x = (s8)NudgeX;
  if (PadPressed & 0x40) { NudgesLeft++; if (x != 2) x++; }
  if (PadPressed & 0x20) { NudgesRight++; if (x != -2) x--; }
  if (--TiltClock & 0x80) {
    TiltClock = 60;
    if ((NudgesLeft >= NudgesRight ? NudgesLeft : NudgesRight) >= 7 && !(TiltLeft & 0x80)) {
      TiltLeft--;
      ShowMessage(TiltLeft & 0x80 ? 0x11 : 0x0F);              /* tilt, or a warning */
    }
    NudgesLeft = NudgesRight = 0;
  }
  u8 both = PadPressed & 0x30;
  if (!(FrameCount & 3) && (both == 0 || both == 0x30)) x += x < 0 ? 1 : x > 0 ? -1 : 0;            /* swings back */
  NudgeX = (u8)x;
  for (int b = 2; b >= 0; b--) if (x && InPlay(b)) { if (x > 0) PushRight(b, 10); else PushLeft(b, 10); }
  ShakeCamera();
}
void ShakeCamera(void) {                                       /* 1:C74F */
  u8 shake = 0;
  ScrollXBefore = ScrollX;
  if (ShakeTime) { ShakeTime--; shake = T(0xD76B + (FrameCount >> 1 & 7)); }
  ScrollX = shake + NudgeX;
}
void FlashPolice(void) {                                       /* E:99C9 */
  hw_spend(6 + (Phase == 4 ? 8 : 13)); if (Phase != 4) PoliceFlash = 0;
  hw_spend((PoliceFlash ? 12 : 7) + 18);
  PoliceColour = rom8(14, 0x99E6 + (PoliceFlash & 7));
  if (PoliceFlash) PoliceFlash--;
}

/* ---- sprites ---------------------------------------------------------------------------------------------------------- */
static void PutSprite(u8 y, u8 tile, u8 attr, u8 x) {
  u8 *s = &OamPage[OamNext]; s[0] = y; s[1] = tile; s[2] = attr; s[3] = x; OamNext += 4;
}
/* E:944B. Four sprites. A ball in the lane between plunger and table shows only at its right end. */
static void DrawBall(int b) {
  if (!OamNext || OamNext >= 0xF4 || (!PathLaneExit[b] && BallX[b] < 0xC8)) return;
  u8 x = BallScreenX[b] - ScrollX, y = BallScreenY[b], t = BallTile[b];
  u8 more = t == 0xFF;                                         /* the carry of the first of three additions */
  PutSprite(y, t, 3, x - 8); PutSprite(y + 8, t + 3 + more, 3, x); PutSprite(y, t + 1, 3, x); PutSprite(y + 8, t + 2 + more, 3, x - 8);
}
/* 1:D773. Sprites that come first in the list are in front. A ball beside or below its flipper is drawn before the flippers,
 * one that is above them after; where that is depends on how far the flipper is up. */
static void DrawBallsAndFlippers(void) {
  u8 line[2];
  for (int i = 0; i < 2; i++) line[i] = rom8(0, 0xB007 + (FlipLeftRight[i] & 0x80 ? (u8)(FlipLeftRight[i] + 1) : FlipLeftRight[i]));
  for (int b = 2; b >= 0; b--) {
    if (BallGone[b] || !BallScreenY[b]) { BallLayer[b] = 0xFF; continue; }
    if (!BallPage[b] || (BallPage[b] == 1 && BallY[b] < line[BallX[b] >= 0x78])) { BallLayer[b] = 0; continue; }
    DrawBall(b);
    BallLayer[b] = 1;
  }
  DrawFlippers();
  for (int b = 2; b >= 0; b--) if (!BallLayer[b]) DrawBall(b);
}
/* 1:C88F. Points that float up. Two of them take turns, and each has two pictures that take turns. */
static void DrawPopup(int which) {
  if (!OamNext) return;
  int i = (which ^ FrameCount) >> 1 & 1;
  if (PopupPic[i] & 0x80 || PopupY[i] < ScrollY) return;
  u8 y = PopupY[i] - ScrollY, pic = PopupPic[i];
  if (y >= SpriteFloor) return;
  if (FrameCount & 1) pic += 30;
  for (int n = 0; n < 3; n++, pic++) {
    u8 tile = T(0xC8EC + pic);
    if (!tile) continue;
    PutSprite(y, tile, 0, PopupX[i] + T(0xC928 + pic));
    if (!OamNext) return;
  }
}
/* 1:D421-D4A8 */
static void PlungerAndItsPicture(void) {
  OamPage[0] = 0xF8;
  for (int b = 2; b >= 0; b--) {
    if (BallGone[b] || PathPlunger[b]) continue;
    UpdatePlunger();
    DrawPlunger(PlungerPull);
    u8 k = ram[0x67D];
    if (PlungerPull | PlungerRelease || k < 0x30 || k >= 0x33) return;
    u8 d = ram[0x679] - 0xF6; if (d >= 6) d = 5;               /* probably: an object that stands on the plunger */
    OamPage[0x1D] = T(0xDD9C + d); OamPage[0x21] = T(0xDDA2 + d);
    u8 x = T(0xDDA8 + d);
    OamPage[0x10] = OamPage[0x14] = x; OamPage[0x18] = OamPage[0x1C] = OamPage[0x20] = x + 8;
    for (int i = 3; i >= 0; i--) OamPage[i] = T(0xDDAE + i);
    return;
  }
  if (PlungerPull) { PlungerPull = 0; DrawPlunger(0); return; }                              /* springs back empty */
  for (int i = 0; i < 10; i++) OamPage[3 + 0x28 - i * 4] = rom8(0, 0xB35A + i) - ScrollX;
  OamNext = 0x2C;
}
/* 1:D58E. The kickback's plunger jumps out for 16 frames. */
static void DrawKickback(void) {
  int side = FrameCount & 1;
  if (KickPicture[side] & 0x80) { side ^= 1; if (KickPicture[side] & 0x80) return; }
  u8 pic = KickPicture[side], down = CameraY[0] - 0x6C;
  if (!(FrameCount & 3)) {
    KickPicture[side] = pic + 1 == 4 ? 0xFF : pic + 1;
    return;                                                    /* not drawn in this frame: a slip in the original (BMI after STX) */
  }
  u8 y = 0x90 - down;
  if (OamNext && y < SpriteFloor) PutSprite(y, T(0xC99C + pic), 3, T(0xDD9A + side));
}

/* ---- the rules that belong to no wall ------------------------------------------------------------------------------- */
/* 1:D4F2. The next ball rolls to the plunger as soon as the camera is all the way down. */
static void ServeNextBall(void) {
  if (!BallsToServe || CameraY[0] != 0x6C || GameState) return;
  for (int b = 2; b >= 0; b--) {
    if (!BallGone[b]) continue;
    DialAnimation = 0;
    ServeBall = 0; PlaceBallAtPlunger(b, 0);
    BallsToServe--;
    SoundCh3 = 0x16; SoundCh2 = 0x1E;
    DialFrame = 0x14;
    if (Phase >= 5) Celebration = 0;
    return;
  }
}
/* 0:AFD7. In multiball every point also goes into the jackpot, up to 2,000,000. */
void GrowJackpot(void) {
  if (Phase < 7 || Phase >= 9) return;
  int carry = 0;
  for (int i = 3; i >= 0; i--) {
    u8 v = (u8)(Jackpot[i] + ScoreAdd[i] + carry);
    carry = v >= 100;
    Jackpot[i] = carry ? v - 100 : v;
  }
  if (Jackpot[0] >= 2) { Jackpot[0] = 2; Jackpot[1] = Jackpot[2] = Jackpot[3] = 0; }
}
/* 1:D5E7. Pairs or triples of targets open a bonus stage (0-3). */
static void OpenBonusStage(void) {
  if (!(ObjectStage & 0x80) || !JailDoor || InBonusStage || GameState) return;
  u8 t = BonusTargets; int stage;
  if ((t & 0x03) == 0x03) stage = 0;
  else if ((t & 0x0C) == 0x0C) stage = 1;
  else if ((t & 0xF0) == 0x70) stage = 2;
  else if ((t & 0xF0) == 0x30) stage = 3;
  else {
    if (!(t & 0x80)) return;
    if (!ram[0xF9]) { ram[0xF9] = rom8(0, 0xBDF3 + (t >> 4 & 7)); ShowMessage(0x25); }
    else if (!(ram[0xF9] & 0x80) && ram[0xF9] >= 0x40) {
      ram[0xF9] &= 0x3F; ObjectStage = 0x13; ram[0xD2] = ram[0xC8] = ram[0xC7] = ram[0xC6] = 0xFF;
    }
    return;
  }
  BonusStage = (u8)stage; ram[0xE2] = 0;
  OpenStageDoor();
  ram[0xFE] = (u8)(((ram[0xEF] >> 2) + ram[0xDE]) & 7) << 2;
}
/* What play calculates takes no time here (docs/pc.md); screens that are loaded, the menus and speech are counted cycle by cycle.
 * Where play hands over to one of these, the time it had used by then on the console stands in as one number. Both are
 * estimates from measuring the original, not counts:
 *  - a phrase begins 9045 to 16684 cycles later in the frame than here (13 phrases in 12 games). Its pauses wait for the next
 *    frame, so this only decides something when a pause begins near the end of a frame. The pause menu is opened at the same
 *    place of the frame: there the number decides how many of the three line interrupts have been before it;
 *  - when a ball is over, the original gets to the count screen 4405 to 4471 cycles later than here (18 balls in 6 games).
 *    That screen is loaded without waiting for a blank, so its sound ticks fall where this time puts them. */
enum { PLAY_SO_FAR = 14000, PLAY_BEFORE_COUNT = 4436 };
/* 1:D68D. Speech is played by the processor, sample by sample: the game stands still for it. */
static bool Speak(void) {
  if (SpeechWanted & 0x80) return false;
  hw_write(SND_CHN, 0x0F);
  if (!(SoundOn & 4)) { SpeechWanted = 0xFF; return false; }
  if (GameState == 4) return false;
  if (SpeechDelay) { SpeechDelay--; return false; }
  hw_spend(PLAY_SO_FAR); PlaySpeech(0x46);
  return true;
}
/* 1:D6B1. Multiball begins, one way or the other: all three balls are locked, or one of them has gone. */
static void ReleaseLocks(void) {
  if (Phase >= 7) {
    if (MultiReady) {
      if (BallsLocked != T(0xD8D2 + Phase)) return;
      MultiReady = 0;
    }
    for (int b = 2; b >= 0; b--) if (!BallGone[b] && !(PathLock[b] & 0x80)) {
      if (!(LockDelay[0] | LockDelay[1])) StartLock(0);
      return;
    }
    MultiReady = 0xFF; BallsLocked = 0;
  } else if (!ram[0xB8] && (Phase == 5 || Phase == 6)) {
    u8 was = Phase;
    Phase = T(0xD8B4 + was); StartLock(was);
    MessageIdle = Message = Player | 0x18;
    MultiReady = 0;
  }
}
/* F:F0C7. True: the ball is over, the bonus is counted. */
static bool EndOfBallAndMessage(void) {
  if (EndOfBall && !--EndOfBall) {
    if (!ram[0xFD]) ResetJackpot();
    if (RampCount == 5) ram[0xE7] = Speed;                     /* the speed is kept for the next ball */
    hw_spend(PLAY_BEFORE_COUNT); OpenBonusCount();
    return true;
  }
  if (TiltLeft & 0x80) {
    MessageTimer = TiltLeft;
    if (Message < 0x11 || Message >= 0x15) Message = 0x11;
  } else {
    if (MessageTimer && !(Message == 0x17 && FrameCount & 2) && !--MessageTimer && !ram[0xD4]) {
      ram[0xD4]++; ShowMessage(0x0C); return false;            /* the objects miss a frame then, as in the original */
    }
    if (!MessageTimer) Message = MessageIdle;
  }
  UpdateObjects();                             /* objects and obstacles on the table, spinners */
  return false;
}
/* 1:D74A. START for a moment or for 16 frames. */
bool Pause(void) {
  if (PauseHold) {
    if (PadHeld & 0x10) { if (PauseHold == 15) { if (!GameState) hw_spend(PLAY_SO_FAR); OpenPause(); return true; } PauseHold++; return false; }
    PauseHold = 0;
    return false;
  }
  if (PadPressed & 0x10) PauseHold++;
  return false;
}

void PlayFrame(void) {
  FlashPolice();
  MovePictureParts();                             /* moving parts of the table's picture */
  BallOrder = T(0xD8B3 + BallOrder);                           /* 0-5: which of several balls comes first */
  MusicWanted = 0xFF;
  ChooseMusic();                                /* which music */
  ClearFrameScore();
  ReadPads();                               /* the pads */

  NudgeTable();
  UpdateBalls();
  UpdateFlippers();
  SoundFrame();                               /* the sound player */
  PlungerAndItsPicture();
  if (GameState == 4) { Fade(true, 0, 6); SetSplits(); }
  else {
    SetSplits();                             /* where the interrupt splits the picture */
    PickTextHalf();
    PickMessageText();                              /* text */
    DrawDisplay();
    NextRandom();
    ram[0xDD] = 7;
    if (FrameCount & 1) { UpdateLamps(); if (EndOfBallAndMessage()) return; }
    else { ServeNextBall(); DrawBallPicture(); }
  }
  SpriteFloor = CameraY[0] == 0x6C ? 0xF8 : 0x90;
  BankFrameScore();
  GrowJackpot();
  DrawObjects(0x40);
  DrawBallsAndFlippers();
  DrawObjects(0);
  if (ExtraBalls) for (int i = 0; i < 12 && OamNext; i += 4)
    PutSprite(rom8(15, 0xE15B + i), rom8(15, 0xE15C + i), rom8(15, 0xE15D + i), rom8(15, 0xE15E + i) - ScrollX);
  DrawKickback();
  OpenBonusStage();
  ChangeMusic();                               /* change the music */
  if (Saves & 0x30 && !ram[0xFB] && PadHeld & 0x0F && PadHeld & 0x40) { ram[0xFB]--; Saves -= 0x10; }     /* open: what this calls */
  if (Speak()) return;
  ReleaseLocks();
  if (!GameState && Pause()) return;
  if (!ram[0xFB]) DrawLamps();
  int i = FrameCount & 1;
  PopupY[i]--;
  if (!--PopupTime[i]) PopupPic[i] = 0xFF;
  DrawPopup(0); DrawPopup(2);
  HideSprites(OamNext);                                        /* the rest of the sprites goes below the picture */
  Lightning();
}
