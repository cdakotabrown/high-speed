/* The rules of the table: scoring, the traffic lights, gears, what a drained ball means.
 * `Phase` is the story of the game: 0 green, 1 yellow, 2 red light to complete; 3 all lit, run the light; 4 the chase on the
 * freeway; 5-6 balls get locked; 7-8 multiball, jackpot open; 9-10 multiball, jackpot taken. */
#include "game.h"

/* F:EC4D, EC5F, EC71, EC83. Points of this frame: four bytes with two decimal digits each (0-99), highest first. */
void AddScore(int pair, u8 amount) {
  int carry = 1;
  while (carry && pair >= 0) {
    u8 v = (u8)(ScoreAdd[pair] + amount);
    carry = v >= 100;
    ScoreAdd[pair--] = carry ? v - 100 : v;
    amount = 1;
  }
  ScoreDirty = 0x81;
}
void ClearFrameScore(void) { for (int i = 0; i < 4; i++) ScoreAdd[i] = 0; }                        /* 0:AF9A */
/* 0:AFA5. Adds it to the player's score. Past 99,999,999 the score sticks at 99 99 99 90. */
void BankFrameScore(void) {
  u8 *score = &Scores[Player * 4]; int carry = 0;
  for (int i = 3; i >= 0; i--) {
    u8 v = (u8)(score[i] + ScoreAdd[i] + carry);
    carry = v >= 100;
    score[i] = carry ? v - 100 : v;
  }
  if (carry) { score[0] = score[1] = score[2] = 99; score[3] = 90; }
}
/* 1:C3BE. The speed on the dial. */
void AddSpeed(u8 n) { u8 v = (u8)(Speed + n); Speed = v < 70 ? v : SPEED_MAX; }

/* 0:B364. A message is shown unless one with a higher priority is. */
void ShowMessage(u8 id) {
  MessagePriority = rom8(0, 0xB3D3 + Message);
  if (rom8(0, 0xB3D3 + id) < MessagePriority) return;
  Message = id;
  MessageAnim[1] = rom8(0, 0xB387 + id); MessageAnim[0] = rom8(0, 0xB3AD + id);
  MessageTimer = 90;
}
void MessageForPlayer(void) { Message = MessageIdle = Player; }                                    /* 0:A1BF */
void Say(u8 speech) { SpeechWanted = speech; SpeechDelay = 0; }                                     /* 1:D8AC */
void ResetJackpot(void) { hw_spend(69); for (int i = 3; i >= 0; i--) Jackpot[i] = rom8(1, 0xD8BB + i); }          /* 0:BD17 */
void RepairFlippers(void) {                                                                         /* 0:BE3B */
  for (int i = 2; i >= 0; i--) if (FlipLeftRight[i] & 0x80) FlipLeftRight[i] = 0;
  FlipperHurt[0] = FlipperHurt[1] = 0;
}
/* 0:BCA0 and 1:D8BF. Lets go the balls in the locks, 30 frames from now, and closes the show. */
void StartLock(u8 phase) {
  u8 held = 0;
  for (int b = 2; b >= 0; b--) {
    if (BallGone[b] || PathFirst[b]) continue;
    if (PathLock[b] == 1) LockDelay[0] = 30;
    else if (PathLock[b] == 3) { held++; LockDelay[1] = 30; }
  }
  Celebration = 0xFF; JailOpen = 1;
  if (phase == 6 && held) LockDelay[1] = 80;
}

/* ---- traffic lights ------------------------------------------------------------------------------------------------- */
/* 0:B450. One of 3 x 3 targets: `colour` 1 green, 2 yellow, 4 red. Only the colour of the phase counts. */
static void HitOneLight(u8 colour, int light) {
  if (!(colour & rom8(0, 0xB4A9 + Phase)) || (colour & LightLit[light])) { AddScore(2, 10); return; }
  AddSpeed(1);
  AddScore(1, 1);
  LightLit[light] |= colour;
  u8 full = rom8(0, 0xB4B4 + Phase);
  for (int i = 2; i >= 0; i--) if (LightLit[i] != full) return;
  if (Phase < 2) Phase++;
  else if (Phase == 2) { ShowMessage(6); ram[0xE9] = 2; LockHoles = 0xFF; Phase++; }
  else if (Phase == 4) { LocksOpen--; ShowMessage(0x20); }
}
/* 0:B435. The targets stand close together: one hit can touch two of them. */
void HitLight(u8 colours, int light) {
  for (u8 c = 1; c <= 4; c <<= 1) if (colours & c) HitOneLight(c, light);
}
/* 0:BCD1. Gives one of the missing lights for free, starting at a random one. */
void LightNextTarget(void) {
  if (Phase >= 3) return;
  u8 colour = rom8(0, 0xBCFE + Phase);
  int light = NextRandom() & 3;
  if (light == 3) light = 2;
  while (LightLit[light] & colour) light = (light + 1) % 3;
  HitLight(colour, light);
}
/* 1:C37C. Six targets; the lit one shifts up a gear and lights another on the other side. */
static int HitOneGear(u8 target) {
  target &= 7;
  if (target != GearTarget) { AddScore(2, 10); return -1; }
  GearFlash = rom8(1, 0xC3D9 + target);
  KickbackLoaded = 0;
  int next = (Random[0] >> 1 & 3) | rom8(1, 0xC3CC + target);
  GearTarget = rom8(1, 0xC3D1 + next);
  AddSpeed(2);
  ShowMessage(5);
  if ((u8)(GearCount + 1) != 9) GearCount++;
  AddScore(1, 2);
  return next;
}
/* 1:C373. Returns the number that chose the next target, or -1 if the lit one was not hit (see UpdateBalls). */
int HitGearTarget(u8 two) {
  int first = HitOneGear(two), second = HitOneGear(two >> 4);
  return second >= 0 ? second : first;
}

/* 3:DBF1. A number that rises where something was hit, two at a time; the kind is also the value. */
void ScorePopup(u8 kind, u8 x, u8 y) {
  int slot = PopupPic[1] & 0x80 ? 1 : PopupPic[0] & 0x80 ? 0 : PopupTime[0] < PopupTime[1] ? 0 : 1;
  PopupPic[slot] = (u8)(kind * 3); PopupX[slot] = x; PopupY[slot] = y; PopupTime[slot] = 30;
  u8 value = rom8(3, 0xDC37 + kind);
  if (kind < 5) { AddScore(2, value); return; }
  if (kind == 7) { AddScore(1, value); value = 50; AddScore(2, value); return; }
  AddScore(1, value);
}

/* 3:D0B3. A ball left the table. */
void DrainBall(int b) {
  BallGone[b]++;
  ram[0xB8] = 0;
  if (Phase >= 7 && Phase <= 10) {                             /* multiball ends */
    if (Phase == 8 || Phase == 10) {
      u8 shown = Message;
      MessageForPlayer();
      if (shown >= 0x16 && shown < 0x18) Message = shown;
      ram[0xB1] = 1; LightLit[0] = LightLit[1] = LightLit[2] = 0;
      Phase = 0;
    } else Phase++;
  }
  if (ram[0xD0] || (u8)(BallGone[0] + BallGone[1] + BallGone[2]) != 3) return;
  EndOfBall = 0xD7;
  MusicWanted = 4;
  SoundOnSaved = SoundOn;
  ram[0xD4]++;
}

/* 3:D145. Three spinners: position in 1/256 of 1/16 turn, speed the same per frame. Slowed by $18 per frame when they
 * turn up against their weight and by 8 the other way; 100 points for each half turn. */
void SpinSpinners(void) {
  u8 turns = 0;
  for (int s = 2; s >= 0; s--) {
    if (!SpinnerVelLo[s] && !SpinnerVelHi[s] && !SpinnerPos[s]) continue;
    u8 half = (SpinnerPos[s] + 4) & 8;
    u16 v = get16(SpinnerVelLo, SpinnerVelHi, s), p = (u16)(get16(SpinnerSub, SpinnerPos, s) + v);
    bool back = v & 0x8000;
    SpinnerSub[s] = (u8)p; SpinnerPos[s] = p >> 8 & 15;
    if (((SpinnerPos[s] + 4) & 8) != half) turns++;
    v = SpinnerPos[s] >= 8 ? v + (back ? 0x18 : 8) : v - (back ? 8 : 0x18);
    set16(SpinnerVelLo, SpinnerVelHi, s, v);
    u8 slow;
    if (v >> 8 == 0) slow = (u8)v; else if (v >> 8 == 0xFF) slow = (u8)-(u8)v; else continue;
    if ((SpinnerPos[s] == 0 || SpinnerPos[s] == 15) && slow < 0x28)
      SpinnerPos[s] = SpinnerVelLo[s] = SpinnerVelHi[s] = 0;                                          /* hangs still */
  }
  if (!turns) return;
  SoundCh3 = RampCount >= 3 ? 0x42 : 0x40;
  AddScore(2, RampCount >= 3 ? (u8)(turns * 10) : turns);
}
