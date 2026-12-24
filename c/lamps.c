/* 3:D586 and 3:DB42. The lamps of the table. The rules only keep state (Phase, LightLit, GearTarget ...); every other frame
 * this turns it into 18 bytes with a bit for each lamp, and then lit lamps are drawn as sprites over the table's picture. */
#include "game.h"

enum { BONUS_X = 12, SPEED_TENS = 13, SPEED_ONES = 14 };       /* bytes of Lamps[]; the others are named where they are set */
static u8 T(int addr) { return rom8(3, (u16)addr); }
static bool Blink(void) { return FrameCount & 4; }

/* ---- shows, which take over all lamps -------------------------------------------------------------------------------- */
static int NextShowStep(int n) { CelebrationStep = CelebrationStep + 1 >= n ? 0 : CelebrationStep + 1; return CelebrationStep; }
static void ShowLampPicture(int i) {                                                                    /* 3:D7B7 */
  Lamps[13] = T(0xD7F7 + i); Lamps[14] = T(0xD800 + i); Lamps[12] = T(0xD809 + i); Lamps[8] = T(0xD812 + i);
  Lamps[15] = T(0xD81B + i); Lamps[4] = Lamps[5] = Lamps[6] = Lamps[7] = T(0xD824 + i);
  Lamps[9] = T(0xD82D + i); Lamps[16] = T(0xD836 + i); Lamps[17] = T(0xD83F + i);
}
static void LockWarning(void) { if (LockDelay[0] | LockDelay[1]) Lamps[1] = Blink() ? 0x1C : 0x23; } /* 3:D5F3 */
/* 3:D662. True: the show did all lamps. */
static bool LampShow(void) {
  switch (Celebration) {
    case 0: ShowLampPicture(NextShowStep(10) >> 1); return true;
    case 2: if (Message != 0x16 && Message != 0x17) { Celebration = 0xFF; return false; }           /* the jackpot's text is gone */
      /* fall through */
    case 1: ShowLampPicture((NextShowStep(8) >> 1) + 5); LockWarning(); return true;
    case 3:                                                    /* a snake of 4 groups runs over the table, faster and faster */
      Lamps[3] = 4;
      if (!--CelebrationTimer[0]) {
        CelebrationTimer[0] = CelebrationTimer[1] >> 2 ? CelebrationTimer[1] >> 2 : 1;
        CelebrationStep = (CelebrationStep + 1) & 0x1F;
        if (!CelebrationStep && !--CelebrationTimer[1]) { Celebration = 0xFF; return false; }
      }
      for (int i = 0; i < 4; i++)
        for (u8 y = T(0xD6DE + ((CelebrationStep + i) & 0x1F)); T(0xD6FE + y); y += 2) Lamps[T(0xD6FE + y)] |= T(0xD6FF + y);
      return true;
  }
  return false;
}

/* ---- one group after the other --------------------------------------------------------------------------------------- */
static void TrafficLights(void) {                                                                   /* 3:DAC8 */
  if (Phase == 3 && Message == 6) {                            /* the red light has just been completed */
    int i = FrameCount >> 2 & 1;
    Lamps[4] = Lamps[5] = Lamps[6] = Lamps[7] = T(0xDB3D + i); Lamps[1] = T(0xDB3F + i);
    if (MessageTimer < 8) { MessageTimer = 0x80; Message++; }
    return;
  }
  u8 wanted = Blink() ? T(0xDB28 + Phase) : 0;                 /* the colour that is still to be hit */
  for (int i = 2; i >= 0; i--) Lamps[4 + i] = (LightLit[i] & T(0xDB2F + Phase)) | T(0xDB21 + Phase) | wanted;
  Lamps[7] = T(0xDB36 + Phase);
}
static void Speedometer(void) {                                                                     /* 3:D9D8 */
  u8 shown = Speed;
  if (!(DialAnimation & 0x80)) {                               /* the needle plays an animation */
    u8 slow = (u8)(DialAnimation << 2) | 2;
    if (!(FrameCount & slow)) DialFrame++;
    u8 f = DialFrame & 0x7F;
    if (f >= 0x2F) f &= 0x0F;
    if (slow != 2 && f == 0x23) DialAnimation = 0xFF;
    shown = T(0xDA52 + f);
  }
  u8 v = T(0xDA82 + shown);
  Lamps[SPEED_TENS + T(0xDA37 + (v & 15))] = T(0xDA41 + (v & 15));
  Lamps[SPEED_ONES] |= T(0xDA4B + (v >> 4)) | (RampCount == 5 ? 0x80 : 0);
}
static void Gears(void) {                                                                           /* 3:D913 */
  Lamps[15] = Blink() ? 0 : T(0xD95A + GearTarget);
  if (GearFlash & 0x80) return;
  Lamps[15] |= T(0xD978 + GearFlash); Lamps[1] = T(0xD960 + (GearFlash >> 2));
  GearFlash++;
  if (GearFlash == 0x60 || GearFlash == 0x30) GearFlash = 0xFF;
}
static void Ramps(void) {                                                                           /* 3:D87C */
  Lamps[3] = T(0xD94E + ExtraBallLights) | (FrameCount & 8 ? T(0xD954 + ExtraBallLights) : 0);
  for (int i = 1; i >= 0; i--) {                               /* counts down from $8C (inlane) or $A0 (ramp made) */
    u8 t = RampShot[i];
    if (!t) continue;
    if (t >= 0x8E) {
      Lamps[3] = T(0xD860 + t);
      if (t & 2) Lamps[1] |= T(0xD911 + i);
    } else {
      if (t >= 0x80 && T(0xD884 + t)) Lamps[1] |= T(0xD911 + i);
      if (!((FrameCount & 4) ^ T(0xD900 + i))) continue;       /* the time runs only while the lamp is on */
      Lamps[16] |= T(0xD902 + i);
    }
    RampShot[i] = t - 1 == 0x8D ? 0 : t - 1;
  }
  if (RampCount >= 3) Lamps[16] |= 0x0C;                       /* spinners are worth 1000 */
}
static void JailAndExtraBall(void) {                                                                /* 3:D848 */
  Lamps[17] = (ExtraLit ^ 1) | (!LocksOpen && Phase == 4 ? 2 : 0) | (RampCount >= 3 ? 4 : 0) | (JailDoor && BonusTargets & 0x80 ? 8 : 0);
}
static void Locks(void) {                                                                           /* 3:D609 */
  u8 a = 0;
  if (!(LockHoles & 0x80) && BonusX != 4) a |= 0x10;
  if (!(LockHoles & 0x80) && Phase < 4) a |= 0x08;             /* run the red light */
  if (Phase == 4) a |= 0x04;
  if (Phase >= 7) a |= 0x02;
  if (Phase == 7 || Phase == 8) a |= 0x01;                     /* jackpot */
  if (!Blink()) a = 0;
  if (Phase == 4 && (!LocksOpen || Blink())) a |= 0x20;
  Lamps[8] = a;
}
void UpdateLamps(void) {
  for (int i = 0; i < 18; i++) Lamps[i] = 0;
  if (BumperTimer) { Lamps[2] = BumperHit; BumperTimer--; }
  if (LampShow()) return;
  TrafficLights(); Speedometer(); Gears(); Ramps();
  Lamps[BONUS_X] = T(0xD877 + BonusX);
  JailAndExtraBall(); Locks();
  u8 kicks = KickbackUsed ? KickbackUsed : FrameCount >> 2 & 1;
  if (Saves & 0xC0) { Lamps[10] = Blink() ? 2 : 0; kicks |= FrameCount >> 1 & 2; }
  Lamps[11] = kicks ^ 1;
  Lamps[9] = !KickbackLoaded && !Blink() ? 3 : 0;
  LockWarning();
}

/* 3:DB42. 132 sprites, half of them in each frame, and every second time in the opposite order: the NES shows only 8 sprites
 * in a line, and this way it is not always the same ones that are missing. */
void DrawLamps(void) {
  if (TiltLeft & 0x80 || !OamNext) return;
  int phase = FrameCount & 3, step = phase < 2 ? -2 : 2;
  for (int i = phase < 2 ? 0x83 - phase : phase & 1; i >= 0 && i < 0x84; i += step) {
    int y = T(0xDD0E + i) - CameraY[0];
    if (!(Lamps[T(0xDC8A + i)] & T(0xDF1E + i)) || y < 0 || y >= 0x92) continue;
    u8 *s = &OamPage[OamNext];
    s[0] = (u8)y; s[1] = T(0xDD92 + i); s[2] = T(0xDE9A + i); s[3] = T(0xDE16 + i) - ScrollX;
    OamNext += 4;
    if (!OamNext) return;
  }
}
