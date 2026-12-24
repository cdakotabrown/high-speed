/* Everything that comes onto the table and goes again: things that walk, fly or drive, the prizes, the ways into the bonus
 * stages. There are four places for them; places 0-2 are filled in turn, place 3 is for the prize and for the thing that
 * brings back a lost flipper. Kind[] is the state: a thing that changes its behaviour changes its number.
 * What the pictures show was not looked at for all of them; the comments say what the code does. */
#include "game.h"

#define ObjX    (&ram[0x673])
#define ObjY    (&ram[0x677])
#define Kind    (&ram[0x67B])
#define Clock   (&ram[0x67F])                           /* step of the animation */
#define VarA    (&ram[0x683])
#define VarB    (&ram[0x687])
#define Dir     (&ram[0x69D])                           /* bit 7 mirrored; on a path: bits 4-7 direction, 0-3 steps left */
#define Count   (&ram[0x6A1])
#define FracX   (&ram[0x6A5])
#define FracY   (&ram[0x6A9])
#define Rider   (&ram[0x6AD])                           /* ball that sits on it, negative = none */
#define Becomes (&ram[0x6B1])
#define Morph   (&ram[0x6B5])
#define Guest   (&ram[0x795])
#define Victim  (&ram[0x79F])
#define ImpactGlow ram[0xD3]
#define Shine   ram[0x3A]
#define PicturePart ram[0xBC]
#define PartDone ram[0xC6]
#define NONE 0xFF

static u8 T(int a) { return romp(2, a); }

/* 3:D11C. Into the list of pictures for this frame. attr: bits 0-1 colours, 6 drawn in the first layer, 7 mirrored */
static void Show(int i, u8 pic, u8 attr) {
  u8 n = ram[0xDD];
  if (n & 0x80) return;
  ram[0x648 + n] = pic; ram[0x668 + n] = attr & 3; ram[0x660 + n] = attr; ram[0x7BD + n] = attr & 0x40;
  ram[0x650 + n] = ObjX[i]; ram[0x658 + n] = ObjY[i];
  ram[0xDD]--;
}
static void Remove(int i) { Kind[i] = 0; }
/* 2:A632. Counts 0 .. n-1 and starts again */
static u8 Cycle(int i, u8 n) { u8 t = Clock[i] + 1; return Clock[i] = t < n ? t : 0; }
/* 2:A5BF. Has the table been pushed more than n times within the last second? */
static bool ShakenOff(u8 n) { int t = n - NudgesLeft; t = (u8)t - NudgesRight - (t < 0); return t & 0x80; }

/* 3:CF63. The ball within a box around the thing; NONE if there is none. Boxes: 13 kinds. */
static struct { u8 dx, dy, side, below; } near;                /* distances; side and below: with their sign */
static u8 NearBall(int i, int box) {
  int top = (u16)(0x100 + ObjY[i] - (T(0xCFD6 + box) | T(0xCFE3 + box) << 8));
  u8 left = ObjX[i] - T(0xCFF0 + box);
  for (int b = 2; b >= 0; b--) {
    if (BallGone[b] || OnRail[b]) continue;
    int d = (BallPage[b] << 8 | BallY[b]) - top;
    near.below = near.dy = (u8)d;
    if (d > 255 || d < -256) continue;
    if (d < 0) near.dy = (u8)-d;
    if (near.dy >= T(0xCFFD + box)) continue;
    near.side = BallScreenX[b] - left;
    near.dx = BallScreenX[b] >= left ? near.side : -near.side;
    if (near.dx < T(0xD00A + box)) return (u8)b;
  }
  return NONE;
}
static u8 BallAtPlunger(void) { for (int b = 2; b >= 0; b--) if (!BallGone[b] && !PathPlunger[b]) return (u8)b; return NONE; }   /* 3:C8B6 */
static u8 BallSpeedOf(u8 b) { return BallVXHi[b] >= BallVYHi[b] ? BallVXHi[b] : BallVYHi[b]; }                     /* 3:CED8 */

/* ---- ways to end ------------------------------------------------------------------------------------------------------- */
static void Burst(int i) { SoundCh3 = 0x30; Kind[i] = 0x10; Clock[i] = 0; }                                          /* 3:CCEF */
static void BurstNow(int i) { Burst(i); Show(i, 0x2D, 0); }
static void BurstSideways(int i, u8 dx) { ObjX[i] += dx; Burst(i); }                                                 /* 3:CCE8 */
static void Fade29(int i) { SoundCh3 = 0x18; Kind[i] = 0x29; Clock[i] = 0; }                                         /* 3:C6E7 */
static void Fade2A(int i) { SoundCh3 = 0x18; Kind[i] = 0x2A; Clock[i] = 0; }                                         /* 3:CE8D */
/* 28, 29, 2A: it dissolves in four pictures */
static void Dissolve(int i, u8 first, u8 attr) { u8 t = Cycle(i, 16); if (!t) Remove(i); else Show(i, (t >> 2) + first, attr); }   /* 2:B651 */
static u8 Flipped(int i) { return Dir[i] & 0x20 ? 0x83 : 3; }                                                        /* 3:D280 */
static void Kind28(int i) { Dissolve(i, 0x75, Flipped(i)); }
static void Kind29(int i) { Dissolve(i, 0x7D, 0); }
static void Kind2A(int i) { Dissolve(i, 0x79, 2); }
static void Kind10(int i) { u8 t = Cycle(i, 20); if (!t) Remove(i); else Show(i, (t >> 2) + 0x2D, 0); }

/* 3:C499. Splinters: a list of y, picture, attributes, x for places n .. 0 */
static void Splinters(u16 list, int n, u8 dx, u8 dy) {
  for (; n >= 0; n--, list += 4) {
    ram[0x160 + n] = T(list) + dy; ram[0x7D5 + n] = T(list + 1); ram[0x7C5 + n] = T(list + 2); ram[0x140 + n] = T(list + 3) + dx;
    u8 r = NextRandom();
    ram[0x6C9 + n] = ram[0x6B9 + n] = r;
    ram[0x1B0 + n] = (r >> 1 & 8) | ((n & 1) ^ 7);
  }
}
static void BlowUp(int i, int which) {                         /* 3:C473 */
  SoundCh3 = 0x30; ram[0xF4] = 0x30;
  Splinters((u16)(T(0xC4D5 + which) | T(0xC4D7 + which) << 8), T(0xC4D9 + which), ObjX[i] - T(0xC4DB + which), 0x6C - ScrollY);
}
/* 3:C3B9 */
void SplintersAt(int which) {
  Splinters((u16)(T(0xC3EB + which) | T(0xC3EF + which) << 8), T(0xC3E7 + which), ram[0x455], 0xF8 - ram[0x456]);
  for (int n = 7; n >= 0; n--) ram[0x1B0 + n] &= 0xF7;
}
/* 3:CB78. A flipper bursts. 0 left, 1 right, 2 the upper one */
static u8 burstAt; static u16 burstList;
static void BurstList(u8 pic, u8 mirror, u8 dx, u8 plus) {     /* 3:CC17 */
  burstList = (u16)(T(0xCC2F + pic) | T(0xCC37 + pic) << 8);
  burstAt = ((u8)(T(0xCC3F + pic) - dx) ^ mirror) + plus;
}
static void BurstFlipper(int f) {
  u8 dy = T(0xCCBF + f), group = T(0xCCBC + f), mirror = T(0xCCB3 + f), plus = T(0xCCB6 + f), more = T(0xCCB9 + f);
  if (dy) dy += ScrollY;
  u8 dx = (mirror ^ ScrollX) + 1;
  BurstList((FlipLeftRight[f] >> 1) | group, mirror, dx, plus);
  FlipLeftRight[f] = 0xFF;
  u8 y = 0;
  for (int n = f == 2 ? 7 : 15; n >= 0; n--) {
    if (!T(burstList + y)) { BurstList(group | 3, mirror, dx, plus); y = 0; }
    ram[0x160 + n] = T(burstList + y) - dy; y++;
    u8 pic = T(burstList + y); y++;
    ram[0x7D5 + n] = pic & 0x7F;
    u8 x = ((u8)(T(burstList + y) - dx) ^ mirror) + plus; y++;
    ram[0x140 + n] = x;
    u8 r = NextRandom();
    ram[0x6C9 + n] = ram[0x6B9 + n] = r;
    ram[0x1B0 + n] = (u8)(((r >> 1 & 8) | 4) + 2 + (x < burstAt)) | (pic & 0x80) | more;
    ram[0x7C5 + n] = 0;
  }
}

/* ---- walking along a path ------------------------------------------------------------------------------------------------ */
/* 3:C610-C623 */
static void BringBackFlipper(int f) { if (f == 2) FlipLeftRight[2] = 4; else { FlipperHurt[f] = 0; FlipLeftRight[f] = 2; } }
/* 3:C5AB. It has arrived with the flipper: waits while a ball is in the way. */
static void PutFlipper(int i) {
  int f = Clock[i];
  for (int b = 2; b >= 0; b--) {
    if (BallGone[b] || BallPage[b] != 1 || BallX[b] < T(0xC604 + f) || BallX[b] >= T(0xC607 + f) || BallY[b] < T(0xC60A + f)) continue;
    if (f != 2 || BallY[b] < T(0xC60D + f)) { Dir[i] |= 0x8F; return; }
  }
  Dir[i] &= 0x70;
  Clock[i] = 0xFF;
  BringBackFlipper(f);
}
/* 3:C6B3. The ball that sat on it falls off, and it dissolves. */
static void ThrowRider(int i, u8 vx, u8 vyHi) {
  u8 b = Rider[i]; int y = 0x100 + ObjY[i] - 0x15;
  BallVXLo[b] = vx; BallVXHi[b] = BallVYLo[b] = BallUp[b] = 0; BallVYHi[b] = vyHi;
  BallX[b] = 0x79; BallY[b] = (u8)y; BallPage[b] = (u8)(y >> 8);
  CarriedBy[b] = Rider[i] = NONE;
  Fade29(i);
}
/* What comes after path VarB[i]? */
static u8 PathEnd(int i) {
  switch (VarB[i]) {
    case 0: case 4: return T(0xC694 + (Rider[i] & 0x80 ? NextRandom() & 3 : 4));
    case 1: case 2: return 4;
    case 3: return 0;
    case 5: if (Rider[i] & 0x80) Fade29(i); else ThrowRider(i, 0, 1); return 0;
    case 6: return 6;
    case 10: case 11: return VarB[i];
    default: Remove(i); return 0;
  }
}
static void NextPathStep(int i) {                              /* 3:C62C */
  for (;;) {
    u16 path = (u16)(T(0xC6FE + VarB[i]) | T(0xC70A + VarB[i]) << 8);
    u8 c = T(path + VarA[i]);
    if (c) { Dir[i] = c & 0x80 ? c | Dir[i] : c; VarA[i]++; return; }
    VarB[i] = PathEnd(i);
    if (Kind[i] == 0 || Kind[i] == 0x29) return;
    VarA[i] = 0;
  }
}
static void StartPath(int i) { VarA[i] = 0; NextPathStep(i); }                                                       /* 3:C627 */
static void FollowPath(int i) {                                /* 3:C539 */
  if (!(Dir[i] & 15)) { NextPathStep(i); if (Kind[i] == 0 || Kind[i] == 0x29) return; }
  Dir[i]--;
  static const s8 dx[8] = { 0, 1, 1, 1, 0, -1, -1, -1 }, dy[8] = { -1, -1, 0, 1, 1, 1, 0, -1 };
  int d = Dir[i] >> 4;
  if (d < 8) { ObjX[i] += dx[d]; ObjY[i] += dy[d]; }
  else if (Kind[i] == 1) PutFlipper(i);
}

/* ---- 1: brings a new flipper; the same vehicle takes balls away as kind 17 ----------------------------------------------- */
static void ShowCarrier(int i, u8 mask) {                      /* 2:A667 */
  if (!(FrameCount & mask) && MusicNow != 2) SoundCh3 = 0x2C;
  if (VarB[i] & 0x80) Show(i, T(0xA6BF + (VarA[i] >> 2)), T(0xA6C3 + (VarA[i] >> 2)));
  else Show(i, (FrameCount >> 1 & 1) + 1, (Dir[i] & 0x40) << 1 | 0x43);
  if (!(Clock[i] & 0x80)) Show(i, T(0xA6B5 + Clock[i]), T(0xA6BA + Clock[i]));                 /* what hangs from it */
}
static void Kind01(int i) {
  FollowPath(i);
  bool away = !(Dir[i] & 0x80) && Clock[i] & 0x80;
  if (away) { if (Dir[i] & 0x40) ObjX[i]--; else ObjX[i]++; }
  ShowCarrier(i, away ? 6 : 14);
}

/* ---- 2, 3, 4 on the left, 5, 6, 7 on the right: falls down the inlane, waits, and takes the flipper with it --------------- */
static void Kind04(int i) {                                    /* 2:A550 */
  if (NearBall(i, 0) != NONE) { BurstNow(i); return; }
  bool falling = ShakenOff(4) && Clock[i] < 0x50;
  if (falling) { Clock[i] -= 2; if (!Clock[i]) { Remove(i); return; } }
  else {
    u8 t = Cycle(i, 0x80);
    if (!t) { Remove(i); return; }
    if (t == 0x50) { int f = ObjX[i] >> 7; if (!(FlipLeftRight[f] & 0x80)) { FlipperHurt[f] = 1; FlipLeftRight[f] = 0xFF; } }
  }
  Show(i, T(0xA5A8 + (Clock[i] >> 4)), Kind[i] == 4 ? 0x80 : 0);
}
static void BurstUp(int i) { ObjY[i] -= 3; Burst(i); }                                                               /* 2:A62D */
static void Kind03(int i) {                                    /* 2:A5C8 */
  if (NearBall(i, 2) != NONE) { BurstUp(i); Show(i, 0x2D, 0); return; }
  u8 t = Cycle(i, 16);
  if (t) { Show(i, (t >> 2) + 8, 0); return; }
  Kind[i]++; Clock[i] = 0x18;
  Kind04(i);
}
static void Kind02(int i) {                                    /* 2:A600 */
  if (NearBall(i, 1) != NONE) { BurstUp(i); Show(i, 0x2D, 0); return; }
  if (!++ObjY[i]) { ObjY[i]--; ObjX[i]++; Kind[i]++; Clock[i] = 0; Kind03(i); return; }
  u8 t = ObjY[i] & 0x1F;
  if (t == 14 || t & 1) { if (Kind[i] == 2) ObjX[i]++; else ObjX[i]--; }
  Show(i, 3, 0);
}

/* ---- 8: a ball can land on it and rides along ------------------------------------------------------------------------------ */
static void Kind08(int i) {                                    /* 3:CF03 */
  FollowPath(i);
  if (Kind[i] == 0x29) { Kind29(i); return; }
  if (!(Rider[i] & 0x80)) {
    FollowPath(i);                                             /* twice as fast with a ball on it */
    if (Kind[i] == 0x29) { Kind29(i); return; }
    if (ShakenOff(5) && VarB[i] == 5) {
      BallLeft[Rider[i]] = Random[1] & 1;
      ThrowRider(i, Random[2] | 0x80, 0);
      Kind29(i); return;
    }
    BallY[Rider[i]] = ObjY[i] - 0x15; BallPage[Rider[i]] = 1;
  } else {
    u8 b = NearBall(i, 0);
    if (b != NONE) {
      if (BallSpeedOf(b) >= 4) { Fade29(i); Kind29(i); return; }
      if (VarB[i] != 5) { CarriedBy[b] = (u8)i; Rider[i] = b; }
    }
  }
  Show(i, Cycle(i, 16) >> 2 | 0x10, 0);
}
/* ---- 9: slows balls down ---- */
static void Kind09(int i) {                                    /* 3:CEBD */
  u8 b = NearBall(i, 5);
  if (b != NONE) {
    if (BallSpeedOf(b) >= 3) { Fade2A(i); Kind2A(i); return; }
    if (!(FrameCount & 2)) { set16(BallVXLo, BallVXHi, b, get16(BallVXLo, BallVXHi, b) >> 1); set16(BallVYLo, BallVYHi, b, get16(BallVYLo, BallVYHi, b) >> 1); }
  }
  Show(i, T(0xCED4 + (Cycle(i, 16) >> 2)), 2);
}
/* ---- A: catches a ball, holds it for 96 frames and lets it go another way ---- */
static void ThrowGuest(int i) {                                /* 3:CE26 */
  u8 b = Guest[i];
  if (!(b & 0x80)) BallVYLo[b] = BallVYHi[b] = BallVXLo[b] = BallVXHi[b] = 0;
  SoundCh3 = 0x18; Kind[i] = 0x28; Clock[i] = 0;
}
static void Kind0A(int i) {                                    /* 3:CE49 */
  u8 b = Guest[i];
  if (!(b & 0x80)) {
    if (!--Clock[i]) { PathEffect[b] = 1; EffectTimer[b] = 0; SoundCh3 = 0x18; PathCarried[b] = NONE; Guest[i] = NONE; }
    if (ShakenOff(5)) { ThrowGuest(i); Kind28(i); return; }
    if (FrameCount & 2) {
      if (BallScreenX[b] != ObjX[i]) BallX[b] += BallScreenX[b] > ObjX[i] ? -1 : 1;
      u8 y = ObjY[i] - 0x1E;
      if (y != BallY[b]) BallY[b] += y < BallY[b] ? -1 : 1;
    }
  } else if ((b = NearBall(i, 6)) != NONE) { Guest[i] = b; PathCarried[b] = (u8)i; Clock[i] = 0x60; }
  else if (!(FrameCount & 6)) FollowPath(i);
  Show(i, (FrameCount >> 4 & 1) + 0x17, Flipped(i));
}

/* ---- B, C: runs after the ball and hits it; 16: it was hit hard and flies off the table ------------------------------------- */
static void ShowDazed(int i, u8 pic) { Show(i, pic, (FrameCount >> 2 & 3) | (Dir[i] & 0x80) | 0x40); }              /* 3:CAD2 */
static void ShowChaser(int i, u8 pic) {                        /* 3:CAC9 */
  if (VarA[i]) { VarA[i]--; ShowDazed(i, pic); } else Show(i, pic, Dir[i] | 0x40);
}
static void Kind16(int i) {                                    /* 2:BB0D */
  int v = VarA[i] << 8 | VarB[i], y = ObjY[i] << 8 | Count[i];
  if (Clock[i]) { y += v; v += 0x30; } else { y -= v; v -= 0x22; if (v < 0) { Clock[i]++; v = 0; } }
  Count[i] = (u8)y; ObjY[i] = (u8)(y >> 8); VarB[i] = (u8)v; VarA[i] = (u8)(v >> 8);
  ObjX[i] += Dir[i] & 0x80 ? -5 : 5;
  if (ObjX[i] >= 0xF8 || ObjX[i] < 0x10) Remove(i); else ShowDazed(i, 0x1C);
}
static void HitChaser(int i) { Kind[i] = 0x16; VarB[i] = NextRandom(); Clock[i] = 0; VarA[i] = 1; Unused43B[0] = Unused43B[1] = Unused43B[2] = 0; }  /* 3:CA74 */
static void Kind0B(int i) {                                    /* 3:CA32 */
  u8 b = NearBall(i, 8), steps = Clock[i]; int touch = 0;
  if (b != NONE) {                                             /* 3:CAF3 */
    int dx = ObjX[i] - BallX[b];
    if (dx >= 0) { if (dx < 0x10) touch++; if (dx >= 3 && ObjX[i] != 0x69) { ObjX[i]--; steps++; Dir[i] = 2; } }
    else { if ((u8)dx >= 0xF0) touch++; if ((u8)dx < 0xFD && ObjX[i] != 0x8A) { ObjX[i]++; steps++; Dir[i] = 0x82; } }
    u8 top = ObjY[i] - 8, dy = top - BallY[b];
    if (top >= BallY[b]) { if (dy >= 3 && ObjY[i] != 0xA8) { ObjY[i]--; steps++; } }
    else { if (dy >= 0xF6) touch++; if (dy < 0xFD && ObjY[i] != 0xCC) { ObjY[i]++; steps++; } }
  }
  if (touch == 2) {
    if (BallUp[b] && BallSpeedOf(b) >= 4) {
      if (VarA[i]) { HitChaser(i); Kind16(i); return; }
      VarA[i] = 0x40; SoundCh2 = 0x38;                         /* dazed */
    } else if (!VarA[i]) {
      Kind[i]++; Count[i] = 2;
      if (Unused43B[b] == 8) { PathEffect[b] = 0; EffectTimer[b] = 0; SoundCh3 = 0x24; }       /* the ninth blow destroys the ball */
      else { Unused43B[b]++; PathEffect[b] = 2; EffectTimer[b] = 0x3C; SoundCh3 = 0x2A; }
    }
  }
  Clock[i] = steps < 16 ? steps : 0;
  ShowChaser(i, (Clock[i] >> 3) + 0x1C);
}
static void Kind0C(int i) { if (--Count[i] & 0x80) Kind[i]--; ShowChaser(i, 0x38); }                                /* 3:CA25 */

/* ---- D: walks to a flipper, lays something on it (F) and leaves (E). It goes off after 96 frames ----------------------------- */
static void Knocked(int i) { BurstSideways(i, 0xFE); Show(i, 0x2D, 0); }                                            /* 3:C96A */
static void CopyPlace(int from, int to) { ObjX[to] = ObjX[from]; ObjY[to] = ObjY[from]; VarA[to] = VarA[from]; }    /* 3:CA12 */
static void Kind0D(int i) {                                    /* 3:C975 */
  if (NearBall(i, 3) != NONE) { Knocked(i); return; }
  int f = VarA[i]; bool there = false;
  if (f == 2) {
    if (!(FrameCount & 6)) { SoundCh3 = 0x2C; if (!(FrameCount & 14) && ObjY[i] != 0x72) ObjY[i]--; }
    else if (FrameCount & 2 && ++ObjX[i] >= 0xB0) { ObjX[i]--; there = true; }
  } else {
    if (!(FrameCount & 6)) { SoundCh3 = 0x2C; u8 x = T(0xCA03 + f); if (ObjX[i] < x) ObjX[i]++; else if (ObjX[i] > x) ObjX[i]--; }
    if (++ObjY[i] >= 0xF4) { ObjY[i]--; there = true; }
  }
  if (there) {
    int free = 2; while (free >= 0 && Kind[free]) free--;
    if (free >= 0) { CopyPlace(i, free); Kind[i]++; Kind[free] = 0x0F; Clock[free] = 0x5F; SoundCh3 = 0x2E; }
  }
  Show(i, (Cycle(i, 12) >> 2) + 0x1E, 0);
}
static void Kind0E(int i) { ObjY[i] -= 2; if (ObjY[i] < 0x10) Remove(i); else Show(i, (Cycle(i, 12) >> 2) + 0x32, 0); }   /* 3:C94D */
static void Kind0F(int i) {                                    /* 3:C8D9 */
  if (NearBall(i, 4) != NONE) { Knocked(i); return; }
  int f = VarA[i]; u8 lift = FlipLeftRight[f], target = T(0xCFFD + 4);                       /* with a broken flipper: a value left over */
  if (lift & 0x80) {
    if (ObjY[i] == T(0xC94A + f)) { Knocked(i); return; }
    ObjY[i]++;
  } else {                                                     /* lies on the flipper and goes up with it */
    target = T(0xC944 + (lift >> 1) + (f >= 2 ? 3 : 0));
    if (target < ObjY[i]) ObjY[i] = target; else if (target > ObjY[i]) ObjY[i]++;
  }
  if (--Clock[i] & 0x80) {
    if ((u8)(target - ObjY[i]) >= 2) ram[0xDA + f] = 0x1E; else BurstFlipper(f);
    BurstSideways(i, 0xFC); Show(i, 0x2D, 0);
    return;
  }
  Show(i, (Clock[i] >> 5) + 0x21 + (FrameCount & 2 ? 0x14 : 0), 0);
}

/* ---- 11: something appears; it becomes Becomes[i] ---- */
static void Kind11(int i) {                                    /* 2:BE3C */
  u8 k = Becomes[i], y = 0;
  if (--Morph[i]) y = Morph[i] >> 1; else Kind[i] = k;
  u8 pic = T(0xBE9D + y);
  if (k != 0x0B) { Show(i, pic, T(0xBEAB + k)); return; }
  static const u8 dx[3] = { 0, 8, 0xF6 };
  for (int n = 0; n < 3; n++) { ObjX[i] += dx[n]; Show(i, pic, 2); ObjY[i] += 8; }
  ObjX[i] += 2; ObjY[i] += 0xE8;
}
/* ---- 12: the gate of a ramp, opens and closes; 13: it goes ---- */
static void ShowGate(int i, u8 pic) { Show(i, pic, Dir[i] & 3 && FrameCount & 8 ? Dir[i] | 3 : Dir[i]); }            /* 2:BE00 */
static void Kind12(int i) {                                    /* 2:BDDF */
  u8 t = Clock[i];
  if (t == 0 || t == 8) {
    if (--Count[i]) { ShowGate(i, t ? T(0xBE37 + 2) : 0x3B); return; }
  }
  t = Cycle(i, 20);
  if (!t) { Count[i] = 0x3C; ShowGate(i, 0x3B); return; }
  if (t == 8) Count[i] = 0x20;
  ShowGate(i, T(0xBE37 + (t >> 2)));
}
static void Kind13(int i) { u8 t = Cycle(i, 16); if (!t) Remove(i); else Show(i, T(0xBDDA + (t >> 2)), Dir[i]); }

/* ---- 14: the prize -------------------------------------------------------------------------------------------------------- */
/* 2:BCE3. Sets course for a point: the longer way is walked in whole steps of 4 pixels (fast: 2), the other in proportion. */
static void AimAt(int i, u8 x, u8 y, u8 fast) {
  u8 dir = 0, dx = x - ObjX[i], dy = y - ObjY[i], way;
  int sx = 0, sy = 0;                                          /* in 1/256 of the longer way */
  FracX[i] = FracY[i] = 0; ram[0xFA] = fast;
  if (x < ObjX[i]) { dx = -dx; dir |= 1; }
  if (y < ObjY[i]) { dy = -dy; dir |= 0x80; }
  if (dx >= dy) { sx = 256; sy = dx == dy ? 256 : dy * 256 / dx; way = dx; } else { sy = 256; sx = dx * 256 / dy; way = dy; }
  int shift = fast ? 1 : 2;
  Count[i] = way >> shift;
  sx <<= shift; sy <<= shift;
  VarB[i] = (u8)sx; VarA[i] = (u8)sy;
  Dir[i] = (u8)(dir | sx >> 8 << 4 | sy >> 8 << 1);
}
/* 2:BB99. False when it has arrived. */
static bool Fly(int i) {
  if (!--Count[i]) return false;
  int x = ObjX[i] << 8 | FracX[i], y = ObjY[i] << 8 | FracY[i], sx = (Dir[i] >> 4 & 7) << 8 | VarB[i], sy = (Dir[i] >> 1 & 7) << 8 | VarA[i];
  x += Dir[i] & 1 ? -sx : sx; y += Dir[i] & 0x80 ? -sy : sy;
  FracX[i] = (u8)x; ObjX[i] = (u8)(x >> 8); FracY[i] = (u8)y; ObjY[i] = (u8)(y >> 8);
  return true;
}
static void Kind15(int i) { if (Fly(i)) return; Remove(i); BonusTargets += T(0xBB97 + Clock[i]); }                  /* on its way to the display */
static void Kind14(int i) {                                    /* 2:BCA0 */
  if (!JailDoor) { Remove(i); return; }
  u8 what = Clock[i];
  if (NearBall(i, 0) == NONE && Message != 0x22 && !ram[0xFB]) {
    Show(i, T(0xBCDB + (what < 4 ? what : (FrameCount >> 3 & 3) | 4)), FrameCount >> 2 & 3);
    return;
  }
  SoundCh1 = T(0xBC8B + what);
  if (what < 2) {                                              /* a part for one of two pictures: it flies down to the display */
    Kind[i]++;
    ObjY[i] = ObjY[i] >= ScrollY ? ObjY[i] - ScrollY : 0;
    int n = (BonusTargets >> (what ? 2 : 0) & 3) + T(0xBC8F + what);
    AimAt(i, T(0xBC91 + n), T(0xBC97 + n), 0);
    return;
  }
  Remove(i);
  if (what == 2) { u8 worth = ram[0xC5]; if (worth != 9) ram[0xC5]++; ScorePopup(worth, ObjX[i] - 14, ObjY[i]); }   /* points, more each time */
  else if (what == 3) { if (!(ram[0xD2] & 0x80)) ram[0xD2] = 0x20; }                         /* sweeps everything else off the table */
  else { MusicWanted = ram[0xF0] = 6; ExtraBalls++; MessageAnim[1] = 0; MessageAnim[0] = 14; Message = 0x0A; MessageTimer = 90; }
}

/* ---- 17: comes in from the right, picks up a ball in the middle and drains it, if it is not shaken off -------------------------- */
static void ShowSnatcher(int i, u8 pic, u8 mask) {             /* 2:BA65 */
  u8 n = (FrameCount >> 1 & 7) + pic;
  Show(i, T(0xBABD + n), T(0xBAE5 + n)); Show(i, 0x81, 3);
  ShowCarrier(i, mask);
}
static void Kind17(int i) {                                    /* 2:B9EE */
  u8 b = Victim[i];
  if (b & 0x80) {
    if (ObjX[i] != 0x78) { if (ObjX[i] >= 0xA8) ObjX[i]--; ObjX[i]--; ShowSnatcher(i, 0, 6); return; }
    b = NearBall(i, 7);
    if (b == NONE) { ShowSnatcher(i, 0, 6); return; }
    int vx = get16(BallVXLo, BallVXHi, b) - 0x20, vy = get16(BallVYLo, BallVYHi, b) - 0x80;
    if (vx < 0) vx = 0;
    if (vy < 0) vy = 0;
    set16(BallVXLo, BallVXHi, b, (u16)vx); set16(BallVYLo, BallVYHi, b, (u16)vy);
    if (!(FrameCount & 2)) {                                   /* pulls it in */
      if (near.side) BallX[b] += near.side & 0x80 ? 1 : -1;
      if (near.below) BallY[b] += near.below & 0x80 ? 1 : -1;
      if (!near.side && !near.below) { PathChopper[b] = 0; Victim[i] = b; }
    }
    ShowSnatcher(i, near.dy < 5 && near.dx < 12 ? 0x10 : 8, 6);
    return;
  }
  if (VarB[i] & 0x80) {                                        /* shaken off: back to the middle, and there it blows up */
    VarA[i] = VarA[i] + 1 < 16 ? VarA[i] + 1 : 0;
    Clock[i] = T(0xBAB9 + (VarA[i] >> 2));
    if (ObjX[i] != 0x78) { ObjX[i]++; ShowSnatcher(i, 0x20, 14); return; }
    if (PathChopper[b]) { ShowCarrier(i, 14); return; }
    BallVYHi[b] = BallVYLo[b] = BallVXHi[b] = 0;
    BallVXLo[b] = Random[1] | 0xC0; BallLeft[b] = BallVXLo[b] & 1;
    Victim[i] = NONE; Remove(i); PathChopper[b] = NONE;
    BlowUp(i, 0);
    return;
  }
  if (PathChopper[b] != 0x1F) { ShowSnatcher(i, 0x18, 6); return; }
  if (ShakenOff(9)) { VarB[i]--; VarA[i] = 0; }
  if (--ObjX[i] < 12) { DrainBall(b); Victim[i] = NONE; Remove(i); return; }
  ShowSnatcher(i, 0x20, 14);
}

/* ---- the ways into the bonus stages, and out again ------------------------------------------------------------------------------- */
static void Shines(u8 a) {                                     /* 2:B939 */
  if (ImpactGlow) { a |= ImpactGlow & 3; ImpactGlow--; } else a |= 3;
  Shine = a;
}
static void ShinesByGlow(void) { Shines(ImpactGlow ? 0 : 0x40); }                                                   /* 2:B94F */
/* 2:B904. In front of the balls or behind them? The X looked at is that of ball i, not b: a slip in the original. */
static void ShinesIfBallNear(int i) {
  for (int b = 2; b >= 0; b--) {
    if (BallGone[b] || BallPage[b] != 1 || BallX[i] < 0x5C || BallX[i] >= 0x94) continue;
    if (!(PathKickout[b] & 0x80) || (BallY[b] >= 0x60 && BallY[b] < 0x83)) { Shines(0x40); return; }
  }
  Shines(0);
}
/* 2:B854. The last ball has gone in: its number goes up. */
static bool BallsAreIn(int i) {
  for (int b = 2; b >= 0; b--) if (!BallGone[b]) return false;
  if (!InBonusStage) return false;
  ram[0xE2] = 2; Kind[i]++;
  return true;
}
static void StageOver(int i) { JailDoor = 1; PicturePart = 0x98; Remove(i); }                                       /* 2:B80D */
static void GoToStage(int i) { EnterStage(); StageOver(i); }                                                        /* 2:B80A */
static void BackFromStage(int i) {                             /* 2:B7FD */
  if (InBonusStage) { BonusTargets &= T(0xB818 + BonusStage); GoToStage(i); } else StageOver(i);
}

/* stage 0: 18 comes up, 19 opens, 1A is open, 1B closes, 1C goes down; 22: gives the ball back */
static void ShowDoor(int i, u8 pic) { ShinesIfBallNear(i); Show(i, 0x64, Shine); Show(i, pic, Shine); }
static void ShowMovingDoor(int i) {                            /* 2:B894 */
  ShinesIfBallNear(i);
  Show(i, 0x64, Shine);
  int n = Clock[i] >> 3;
  Show(i, T(0xB8C7 + n), Shine);
  ram[0x658 + (u8)(ram[0xDD] + 1)] += 0x1F - Clock[i];
  Show(i, T(0xB8CB + n), Shine);
}
static void ShowCar(int i);
static void Kind18(int i) {                                    /* 2:B8CF */
  if (FrameCount & 2) {
    if (Clock[i]) { ObjY[i]--; Clock[i]--; }
    else if (PicturePart & 0x80) { Kind[i]++; PicturePart = 0x94; Clock[i] = 0x1F; }
  }
  ShowDoor(i, 0x69);
}
static void Kind1A(int i) { if (BallsAreIn(i)) PicturePart = 0x92; ShowDoor(i, 0x68); }                             /* 2:B83A */
static void Kind19(int i) {                                    /* 2:B86C */
  if (FrameCount & 2) {
    if (Clock[i]) Clock[i]--;
    else if (PicturePart & 0x80) {
      if (InBonusStage) { Kind[i] = 0x22; ImpactGlow = 0; ShowDoor(i, 0x68); } else { Kind[i]++; Kind1A(i); }
      return;
    }
  }
  ShowMovingDoor(i);
}
static void Kind1B(int i) {                                    /* 2:B81A */
  if (FrameCount & 2) { if (Clock[i] == 0x1F) { PicturePart = 0x94; Kind[i]++; ObjY[i]++; } else Clock[i]++; }
  ShowMovingDoor(i);
}
static void Kind1C(int i) {                                    /* 2:B7E9 */
  ShinesIfBallNear(i);
  if (FrameCount & 2) { ObjY[i]++; if (--Clock[i] & 0x80) { BackFromStage(i); return; } }
  ShowDoor(i, 0x69);
}

/* 2:B1C6. The big ship's lights move faster the lower it is. Its picture lies in memory at $0584. */
static void ShowShip(int i, u8 speed, u8 attr) {
  int shift = speed < 0x40 ? 1 : speed < 0x58 ? 2 : speed < 0x70 ? 3 : 4;
  u8 n = T(0xB25D + (FrameCount >> shift & 3));
  for (int x = 0x42; x != 0x12; x -= 4) ram[0x584 + x] = T(0xB213 + n--);
  int k = FrameCount >> 1 & 7;
  ram[0x595] = T(0xB24D + k); ram[0x599] = ram[0x595] | 0x40;
  ram[0x592] = ram[0x596] = T(0xB255 + k);
  Show(i, 0x9F, attr);
}
static int place;                                       /* the counter of the loop in UpdateObjects */
/* 2:B73F. The ball comes back out of the stage. */
static void GiveBallBack(int i, u8 shipAttr) {
  if (!ImpactGlow) { if (!(FrameCount & 0x3E)) ImpactGlow = 0x1E; }
  else if (ImpactGlow == 15) {
    int b = 2; while (b >= 0 && !BallGone[b]) b--;
    if (b >= 0) {
      InBonusStage--;
      PlaceBallAtPlunger(b, 0);
      PathLaneExit[b] = 1; BallX[b] = 0x78;
      if (!BonusStage) { BallY[b] = 0x88; PathCrash[b] = 0x1F; }
      else if (BonusStage == 4) {
        BallY[b] = 0xBC; BallLeft[b] = NextRandom() & 1; BallVXLo[b] = Random[1] | 0x80;
        Show(b, 0x9F, Shine ^ 3);                              /* for one frame at the place of thing b: a slip, */
        place = b;                                             /* and the loop over the things goes on from there */
        return;
      } else { BallY[b] = 0xC0; PathSink[b] = 0x5F; }
    }
  }
  switch (BonusStage) {
    case 0: ShowDoor(i, 0x68); break;
    case 1: ShowCar(i); break;
    case 4: Show(i, 0x9F, Shine ^ 3); break;
    default: ShowShip(i, ObjX[i], shipAttr);
  }
}
static void Kind22(int i) {                                    /* 2:B73B */
  if (InBonusStage) { GiveBallBack(i, 0); return; }
  bool held = false;
  for (int b = 2; b >= 0; b--) held |= !BallGone[b] && !(PathCrash[b] & 0x80);
  if (!held && NearBall(i, 9) == NONE) { PicturePart = 0x92; Kind[i] = 0x1B; }
  ShowDoor(i, 0x68);
}

/* stage 1: 1D drives in and brakes, 1E waits for the ball, 1F drives off; 20 gives the ball back */
static void Roll(int i) { int x = (ObjX[i] << 8 | Dir[i]) - (VarB[i] << 8 | VarA[i]); Dir[i] = (u8)x; ObjX[i] = (u8)(x >> 8); }   /* 2:B727 */
static void ShowCar(int i) {                                   /* 2:B6DF */
  Shines(0x40);
  u8 v = VarA[i], pic = VarB[i] ? 0x70 : v >= 0xC0 ? 0x71 : v >= 0x80 ? 0x72 : v < 0x10 || v >= 0x60 ? 0x73 : 0x74;
  Show(i, (FrameCount >> 1 & 1) + 0x6D, Shine);
  if (ImpactGlow) Shine &= 3;
  Show(i, pic, Shine);
  Show(i, 0x6F, 3);
}
static void Kind1D(int i) {                                    /* 2:B6B6 */
  Roll(i);
  int v = (VarB[i] << 8 | VarA[i]) - 6;
  if (v < 0) { v = 0; Kind[i]++; if (InBonusStage) { Kind[i] = 0x20; ImpactGlow = 0; } }
  VarA[i] = (u8)v; VarB[i] = (u8)(v >> 8);
  ShowCar(i);
}
static void Kind1E(int i) { u8 b = NearBall(i, 10); if (b != NONE) PathSink[b] = 0; BallsAreIn(i); ShowCar(i); }    /* 2:B6A4 */
static void Kind1F(int i) {                                    /* 2:B683 */
  int v = (VarB[i] << 8 | VarA[i]) + 5; VarA[i] = (u8)v; VarB[i] = (u8)(v >> 8);
  Roll(i);
  if (ObjX[i] < 0x10) BackFromStage(i); else ShowCar(i);
}
static void Kind20(int i) {                                    /* 2:B665 */
  if (InBonusStage) { GiveBallBack(i, 0); return; }
  bool held = false;
  for (int b = 2; b >= 0; b--) held |= !BallGone[b] && !(PathSink[b] & 0x80);
  if (!held) Kind[i] = 0x1F;
  ShowCar(i);
}

/* stage 2: 21 a hatch opens, 23 the rocket comes up, 24-26 its door, 27 the hatch, 2B lift-off */
static void ShowRocket(int i) { ShinesByGlow(); Show(i, 0x89, Shine); Show(i, 0x8B, Shine); }                      /* 2:B5DB */
static void ShowRocketDoor(int i) { ShinesByGlow(); Show(i, 0x8A, Shine); ShowRocket(i); }                         /* 2:B540 */
static void Kind21(int i) {                                    /* 2:B60E */
  bool fresh = Clock[i] == 0xFF;                               /* left over from another thing: 0 then, but not "done" */
  u8 t = Cycle(i, 0x30);
  if (!t && !fresh) { Kind[i] += 2; PicturePart = 0x9E; }
  if (t == 0x28) PicturePart = 0x9C;
  u8 pic = T(0xB638 + (t >> 3));
  Show(i, pic, 3); Show(i, pic, 0x83);
}
static void Kind23(int i) {                                    /* 2:B5B4 */
  if (FrameCount & 2 && --ObjY[i] == 0x77) {
    CopyPlace(i, 2); Remove(i);
    Clock[2] = VarA[2] = 0; Kind[2] = 0x24; PicturePart = 0xA0;
    ShowRocket(i);
    return;
  }
  ShinesByGlow();
  Clock[i] = (u8)(0xC5 - ObjY[i]) >> 2 & 0xFE;
  if (Clock[i] >= 12) Show(i, 0x89, Shine);
  Show(i, 6, Shine);
}
static void Kind25(int i) {                                    /* 2:B502 */
  u8 t = Cycle(i, 0x1C);
  if (t == 0x1B) {
    if (VarA[i]) { Kind[i]--; Clock[i] = 0; ShowRocket(i); return; }
    Kind[i]++;
  }
  int n = t >> 2; if (VarA[i]) n = 6 - n;
  ram[0x6E2] = T(0xB54D + n); ram[0x6E6] = T(0xB554 + n); ram[0x6EA] = T(0xB55B + n);
  ShowRocketDoor(i);
}
static void Kind26(int i) {                                    /* 2:B4DB */
  if (BallsAreIn(i)) { Kind[i] -= 2; VarA[i]++; PicturePart = 0xA2; }
  else { Shines(0x40); u8 b = NearBall(i, 11); if (b != NONE) PathJail2[b] = 0; }
  ShowRocketDoor(i);
}
static void Kind27(int i) { if (Kind[1] == 0x23) { Show(i, 0x88, 0xC3); Show(i, 0x88, 0x43); } }                    /* 2:B59E */
static void Kind2B(int i) {                                    /* 2:B45B */
  if (!(VarA[i] & 0x80) && !(FrameCount & 6)) VarA[i]++;
  int y = (ObjY[i] << 8 | VarB[i]) - VarA[i]; VarB[i] = (u8)y; ObjY[i] = (u8)(y >> 8);
  if (!ObjY[i]) { GoToStage(i); return; }
  if (ObjY[i] == 0x28) PicturePart = 0xA4;
  u8 fire = ObjY[i] == 0x77 ? 0x8C : ObjY[i] >= 0x72 ? 0x90 : ObjY[i] >= 0x68 ? 0x94 : 0x98;
  if (fire == 0x98) VarA[i]++;
  Show(i, (FrameCount >> 2 & 3) | fire, FrameCount & 2 ? 0xC3 : 0x43);
  if (ObjY[i] == 0x77) { ShowRocket(i); return; }
  u8 at = ObjY[i];
  Show(i, 0x9C, 3); ObjY[i] = 0xC5; Show(i, 0x9D, 3); Show(i, 0x9D, 0x83);
  ObjY[i] = at;
}
static void Kind24(int i) {                                    /* 2:B57A */
  u8 t = Cycle(i, 0x20);
  if (!t) {
    if (VarA[i]) { Kind[i] = 0x2B; VarB[i] = 0xFF; Kind2B(i); } else { Kind[i]++; Kind25(i); }
    return;
  }
  ram[0x6DB] = T(0xB596 + (VarA[i] ? (t >> 2) ^ 7 : t >> 2));
  ShowRocket(i);
}

/* ---- 2C-2F: the wheel with the won prize $F9: turns faster and faster, breaks, the prize flies off and is given ------------------- */
static void Notice(void) { Message = 0x24; MessageTimer = 90; MessageAnim[1] = 0; MessageAnim[0] = 14; MusicWanted = 3; }     /* 3:C88F */
static void TurnWheel(int i) {                                 /* 2:B3F4: a circle seen from the side */
  u8 a = Clock[i], up = (u8)(0x7F - rom8(14, 0x8000 + a)) >> 3, side = (u8)(0x7F - rom8(14, 0x8040 + a)) >> 3;
  ram[0x588] = up | 0x20; ram[0x58F] = ram[0x593] = up ^ 0x1F; ram[0x5A0] = (up ^ 0x1F) | 0x20; ram[0x5A4] = ram[0x5A0] + 8;
  ram[0x58C] = up + 0x28; ram[0x597] = ram[0x59B] = up;
  ram[0x587] = ram[0x58B] = side; ram[0x590] = side | 0x20; ram[0x594] = ram[0x590] + 8;
  ram[0x59F] = ram[0x5A3] = side ^ 0x1F; ram[0x598] = (side ^ 0x1F) | 0x20; ram[0x59C] = ram[0x598] + 8;
}
static void ShowPrize(int i, int table, u8 prize) { Show(i, T(table + prize), T(0xB38A + prize)); }                /* 2:B377 */
static void Kind2C(int i) {                                    /* 2:B357 */
  int t = Clock[i] + VarB[i];
  Clock[i] = t & 0x3F;
  if ((u8)t >= 0x40 && ++VarB[i] >= 16) {
    if (VarB[i] > 16) VarB[i]--;
    else {
      u8 prize = ram[0xF9];
      VarA[i] = prize;
      CopyPlace(i, 1); Kind[1] = 0x2D; Clock[1] = 0x2D;
      u8 attr = (T(0xB38A + prize) & 3) | 0x80;
      if (prize == 1) Notice();
      BonusTargets &= 0x7F;
      for (int y = 0x1E; y >= 0; y -= 4, attr ^= 0x80) { ram[0x587 + y] = attr; ram[0x584 + y] = 0xDF; }
    }
  }
  TurnWheel(i);
  if (ObjY[i] != 0xAA) { ObjY[i]--; ObjX[i]--; }
  Show(i, 0x9F, 0);
  ShowPrize(i, 0xB380, VarA[i]);
}
static void Kind2D(int i) {                                    /* 2:B320 */
  u8 prize = ram[0xF9];
  if (!--Clock[i]) {
    Kind[i]++; AimAt(i, T(0xB34E + prize), T(0xB352 + prize), 1);
    Kind[2] = 0x2F; AimAt(2, T(0xB34E + prize), T(0xB352 + prize), 0x2F);
  }
  ShowPrize(i, 0xB385, prize);
}
static void Kind2E(int i) { ShowPrize(i, 0xB385, ram[0xF9]); if (!Fly(i)) Remove(i); }                              /* 2:B317 */
static void Kind2F(int i) {                                    /* 2:B2E2 */
  Clock[i] = (Clock[i] + 16) & 0x3F;
  TurnWheel(i);
  Show(i, 0x9F, 0);
  ShowPrize(i, 0xB380, ram[0xF9]);
  if (Fly(i)) return;
  Remove(i); Kind[1] = 0;
  switch (ram[0xF9]) { case 1: ExtraBalls++; break; case 2: Saves |= 0xC0; break; case 3: Saves |= 8; break; case 4: Saves |= 0x30; break; }
}

/* ---- 30-32: a foot kicks a ball that has been lying at the plunger for too long ---------------------------------------------------- */
static void Kind32(int i) { if (++ObjY[i] & 0x80) Show(i, 0xA6, 3); else Remove(i); }                               /* 2:B261 */
static void Kind30(int i) {                                    /* 2:B282 */
  u8 b = BallAtPlunger();
  if (PlungerPull | PlungerRelease || b == NONE || RailVelLo[b] | RailVelHi[b] | RailPosSub[b] | RailPos[b]) {
    if (Clock[i]) Remove(i); else { Kind[i] += 2; Kind32(i); }
    return;
  }
  if (Clock[i]) { if (!(FrameCount & 6)) Clock[i]--; return; }
  ObjY[i] -= 2;
  if (ObjY[i] == 0xF6) { Kind[i]++; Clock[i] = 5; SoundCh3 = 0x3E; RailVelLo[b] = NextRandom() | 0x80; RailVelHi[b] = 1; }
  Show(i, 0xA6, 3);
}
static void Kind31(int i) { if (!--Clock[i]) Kind[i]++; Show(i, 0xA6, 3); }

/* ---- 33: the ship of stage 3; 34: the picture of the table is put right again ------------------------------------------------------- */
static void Kind33(int i) {                                    /* 2:B129 */
  ShinesByGlow();
  if (PicturePart != 0xFF) return;
  Shine |= 0x40;
  u8 attr = Shine; bool leaves;
  if (VarB[i]) leaves = !(ImpactGlow | InBonusStage);
  else { leaves = BallsAreIn(i); if (leaves) Kind[i]--; }
  if (leaves) {
    u8 wait = VarA[i];
    if (wait) VarA[i]--;
    if (wait >= 0x48) { ShowShip(i, wait, attr); return; }
    ObjY[i] -= wait < 0x20 ? 2 : 1;
    if (ObjY[i] >= 0x20) { ShowShip(i, wait, attr); return; }
    if (!InBonusStage) { PicturePart = 0xB6; Kind[i]++; return; }
    BonusTargets += 0x10;
    GoToStage(i);
    return;
  }
  if (ObjX[i] != 0x78) { if (ObjX[i]++ & 1) ObjY[i]++; }
  else {
    int n = Cycle(i, 10) >> 1;
    Show(i, T(0xB243 + n), T(0xB248 + n) ^ Shine);
    if (VarB[i]) { GiveBallBack(i, attr); return; }
    u8 b = NearBall(i, 12); if (b != NONE) PathSink[b] = 0;
  }
  ShowShip(i, ObjX[i], attr);
}
static void Kind34(int i) { if (PicturePart == 0xFF) StageOver(i); }

/* ---- 35-37: a bubble floats down and grows; the ball comes out of it. 38: goes around in a circle ------------------------------------- */
static void Kind37(int i) {                                    /* 2:B082 */
  ShinesByGlow();
  if (InBonusStage) GiveBallBack(i, 0); else { BlowUp(i, 1); StageOver(i); }
}
static void Kind36(int i) {                                    /* 2:B094 */
  if (++Clock[i] == 0x22) { Kind[i]++; ram[0x596] = 0; ram[0x58E] = 0xEE; ram[0x592] = 0xEF; Kind37(i); return; }
  u8 d = Clock[i] >> 2 < 6 ? Clock[i] >> 2 : 6;
  for (int y = 0x46; y >= 0x12; y -= 4) {
    u8 c = T(0xC0D9 + y);
    ram[0x585 + y] = c < 0x10 ? c + d : c - d;
    if (++ram[0x586 + y] >= 0x28) { ram[0x585 + y] = 12; ram[0x586 + y] = 0x28; }
  }
  Show(i, 0x9F, 0);
}
static void Kind35(int i) {                                    /* 2:B0DA */
  if (ObjY[i] == 0xAA) { Kind[i]++; Clock[i] = 0; Kind36(i); return; }
  if (!(FrameCount & 2)) ObjY[i]++;
  Clock[i]++;
  ObjX[i] = T(0xB0FF + (Clock[i] >> 1 & 0x1F));
  Show(i, 0x9F, 0);
}
static u8 Wave(u8 a) { u8 s = rom8(14, 0x8000 + a) >> 4; return a >= 0x80 ? s : -s; }                               /* 2:B057 */
static void Kind38(int i) { Clock[i] += 3; ObjY[i] = Wave(Clock[i]) + 0xC0; ObjX[i] = Wave(Clock[i] + 0x40) + 0x78; Show(i, 0xAA, 0); }

/* 2:AFC1 */
static void (*const kinds[0x39])(int) = { 0,
  Kind01, Kind02, Kind03, Kind04, Kind02, Kind03, Kind04, Kind08, Kind09, Kind0A, Kind0B, Kind0C, Kind0D, Kind0E, Kind0F, Kind10,
  Kind11, Kind12, Kind13, Kind14, Kind15, Kind16, Kind17, Kind18, Kind19, Kind1A, Kind1B, Kind1C, Kind1D, Kind1E, Kind1F, Kind20,
  Kind21, Kind22, Kind23, Kind24, Kind25, Kind26, Kind27, Kind28, Kind29, Kind2A, Kind2B, Kind2C, Kind2D, Kind2E, Kind2F, Kind30,
  Kind31, Kind32, Kind33, Kind34, Kind35, Kind36, Kind37, Kind38 };

/* 3:CD05. Everything that would be in the way of multiball or of a stage leaves the table at once. */
static void ThrowOut(int i) {
  switch (Kind[i]) {
    case 2: case 3: case 5: case 6: BurstUp(i); break;
    case 4: case 7: case 0x11: Burst(i); break;
    case 8: if (Rider[i] & 0x80) Fade29(i); break;
    case 9: Fade2A(i); break;
    case 0x0A: ThrowGuest(i); break;
    case 0x0B: case 0x0C: HitChaser(i); break;
    case 0x0D: case 0x0F: BurstSideways(i, 0xFE); break;
    case 0x12: Kind[i] = 0x13; Clock[i] = 0; Dir[i] &= 0x80; break;
    case 0x17: if (Victim[i] & 0x80) { CurBall = (u8)i; Remove(i); BlowUp(i, 0); } else VarB[i] = 0xFF; break;
  }
}

/* ---- what comes next ------------------------------------------------------------------------------------------------------------------- */
static void Place(int i, u8 kind, u8 x, u8 y) { Kind[i] = kind; ObjX[i] = x; ObjY[i] = y; }
static void SendCarrier(int i, u8 kind, int from) {            /* 3:C385 */
  Place(i, kind, T(0xC3AD + from), T(0xC3B1 + from)); Clock[i] = (u8)from; VarB[i] = T(0xC3B5 + from);
  if (kind == 0x17) Dir[i] = 0x60; else StartPath(i);
}
/* 3:C20A. 0, 1: a part for one of the two pictures, 2 points, 3 clears the table, 4 an extra ball */
static void PlacePrize(int i) {
  Kind[i] = 0x14;
  int at = NextRandom() & 3; ObjX[i] = T(0xC279 + at); ObjY[i] = T(0xC27D + at);
  if (!ram[0xF0]) { Clock[i] = 4; return; }
  if (BonusTargets & 0x80) { Clock[i] = 2; return; }
  if (Message != 0x22) {
    u8 r = (FrameCount ^ Random[2]) & 0x1F;
    if (r <= 0x14) { Clock[i] = r == 0x14 ? 3 : 2; return; }
  }
  bool second = (BonusTargets & 0x0C) == 0x0C || ram[0xEF] == 0x18, first = (BonusTargets & 3) == 3 || ram[0xDE] == 8;   /* complete already */
  Clock[i] = first ? second ? 2 : 1 : second ? 0 : Random[1] & 1;
}
/* 3:C7E3. Place 3. True: it was filled, nothing else comes in this frame. */
static bool FillLastPlace(void) {
  if (Kind[3] == 1) return false;
  for (int f = 0; f < 3; f++) {
    if (!(FlipLeftRight[f] & 0x80)) continue;
    u8 parts = BonusTargets & 15;
    if (EndOfBall || !parts) break;
    BonusTargets = (BonusTargets & 0xF0) | T(0xC7D3 + parts);  /* a new flipper costs one part */
    SendCarrier(3, 1, f);
    return true;
  }
  if (Kind[3]) return false;
  u8 often = Message == 0x22 || ram[0xFB] ? 0 : 1;
  if ((NextRandom() & T(0xC825 + often)) != 0x25 || PicturePart == 0x18 || BonusTargets & 0x80) return false;
  PlacePrize(3);
  return true;
}
static void LoadShape(int n) { u16 from = (u16)(T(0xC0D2 + n) | T(0xC0D5 + n) << 8); for (int k = T(0xC0CF + n); k >= 0; k--) ram[0x584 + k] = T(from + k); }   /* 3:C0B8 */
static void StageComes(int i, u8 kind) { Kind[i] = kind; JailDoor--; ram[0xD2] = ImpactGlow = 0; ObjectStage = 0xFF; }     /* 3:C1C9 */
/* The makers, 2:BFDB. Returns the place that was filled. */
static int Make(int i, u8 what) {
  int r;
  switch (what) {
    case 0x00: r = Random[2] & 1; Place(i, T(0xC37A + r), T(0xC378 + r), 0x90); break;
    case 0x01: Place(i, 8, 0x7A, 0x78); Rider[i] = NONE; VarB[i] = 0; StartPath(i); break;
    case 0x02: r = Random[2] & 1; Place(i, 9, T(0xC341 + r), T(0xC343 + r)); break;
    case 0x03: r = NextRandom() & 1; VarB[i] = (u8)(r | 10); Place(i, 0x0A, T(0xC328 + r), 0xA0); Guest[i] = 0xA0; StartPath(i); break;
    case 0x04: Place(i, 0x0B, 0x76, 0xB8); Dir[i] = 2; VarA[i] = 0; break;
    case 0x05: r = NextRandom() & 3; if (r == 3) r = Random[1] & 1; VarA[i] = (u8)r; Place(i, 0x0D, 0x70, 0x84); break;
    case 0x06: r = Random[2] & 1; ram[0xE8] = T(0xC2B4 + r); Place(i, 0x12, T(0xC2AE + r), T(0xC2B0 + r)); VarA[i] = Clock[i] = Count[i] = 1; Dir[i] = T(0xC2B2 + r); break;
    case 0x07: Victim[i] = NONE; SendCarrier(i, 0x17, 3); break;
    case 0x08:
      ObjX[i] = 0x78; ObjY[i] = 0x85;
      if (NearBall(i, 9) != NONE) { ram[0xC8] = 2; break; }    /* waits until no ball is in the way */
      if (!ram[0xE2]) ram[0xE2]++;
      ObjY[i] = 0xA5; PicturePart = 0x92; Clock[i] = 0x1F; StageComes(i, 0x18); break;
    case 0x0B: ObjX[i] = 0xF0; ObjY[i] = 0xE0; VarB[i] = Dir[i] = 2; VarA[i] = 0x56; if (!ram[0xE2]) ram[0xE2]++; StageComes(i, 0x1D); break;
    case 0x0D: i--; ObjX[i] = ObjX[2] = 0x78; ObjY[i] = ObjY[2] = 0xC5; Kind[2] = 0x27; ram[0xE2]++; StageComes(i, 0x21); break;
    case 0x13:
      if (!T(0xC0B2 + ram[0xF9])) { BonusTargets &= 0x7F; break; }
      PicturePart = T(0xC0B2 + ram[0xF9]);
      LoadShape(0); Place(i, 0x2C, 0xB8, 0xEA); VarB[i] = 4; VarA[i] = 0; ram[0xD2] = 0; break;
    case 0x18: Place(i, 0x30, 0xD0, 0xFE); Clock[i] = 0xD0; break;
    case 0x19: ram[0xE2]++; PicturePart = 0xB4; LoadShape(1); ObjX[i] = 0x18; ObjY[i] = 0x70; VarA[i] = 0x78; VarB[i] = InBonusStage; StageComes(i, 0x33); break;
    case 0x1C: Notice(); LoadShape(2); PicturePart = 0xB8; Clock[i] = 12; ObjX[i] = 0x78; ObjY[i] = 0x70; StageComes(i, 0x35); break;
    case 0x1D: Place(i, 0x38, 0x78, 0xC0); break;
  }
  return i;
}
static bool IsStage(u8 w) { return w == 8 || w == 0x0B || w == 0x13 || w == 0x19 || w == 0x1C; }
/* 2:BED3. The table's picture has to be ready for a thing before it comes: $C6 says which part was drawn last. */
static void NextObject(void) {
  if (FillLastPlace()) return;
  if (Kind[0] | Kind[1] | Kind[2] || PicturePart != 0xFF || ram[0xF4]) return;
  u8 what; int i = ram[0xC8];
  if (i & 0x80) {
    if (ObjectStage & 0x80 && (FrameCount & 0x3C || Random[2] & 0x0C)) return;
    i = 2;
    if (!(ObjectStage & 0x80)) what = ObjectStage;
    else {
      if (Phase >= 5 || EndOfBall || !(BallGone[0] | BallGone[1] | BallGone[2])) return;
      if (BallAtPlunger() != NONE) what = 0x18;
      else {                                                   /* a list: how many times, what */
        u8 y = ram[0xED];
        if (++ram[0xEE] >= T(0xC84B + y)) { ram[0xEE] = 0; y += 2; if (T(0xC84B + y) & 0x80) y = ram[0xF0] = 0; ram[0xED] = y; }
        what = T(0xC84C + y);
      }
    }
  } else {
    what = ram[0xC7];
    if (!IsStage(what) && ram[0xD2]) { ram[0xC8] = 0xFF; return; }
  }
  if ((what == 0x0B || what == 8) && FrameCount & 2) return;
  if (what == 0x0B || what == 8 || what == 0x13) ObjectStage = 0xFF;
  u8 picture = (u8)(what << 1);
  if (PartDone & 0x80 || PartDone != picture) { PicturePart = picture | 0x80; ram[0xC8] = (u8)i; ram[0xC7] = what; return; }
  ram[0xC8] = 0xFF;
  i = Make(i, what);
  switch (Kind[i]) { case 0: case 0x18: case 0x1D: case 0x21: case 0x2C: case 0x30: case 0x33: case 0x35: return; }
  Becomes[i] = Kind[i]; Morph[i] = 0x1B; Kind[i] = 0x11;
}

/* 3:CCC2 */
void OpenStageDoor(void) { ObjectStage = T(0xCCD9 + BonusStage); ram[0xD2] = ram[0xC8] = ram[0xC7] = ram[0xC6] = 0xFF; ram[0x5D6] = InBonusStage; }

/* 3:D215. The spinners are in the same list; a ball further along their ramp is drawn over them. */
static void ShowSpinners(void) {
  for (int s = 2; s >= 0; s--) {
    u8 n = ram[0xDD];
    if (n & 0x80) return;
    ram[0x650 + n] = T(0xD26E + s); ram[0x658 + n] = T(0xD271 + s); ram[0x660 + n] = T(0xD274 + s); ram[0x668 + n] = 1; ram[0x648 + n] = SpinnerPos[s] + 0x44;
    u16 path = (u16)(T(0xD277 + s) | T(0xD27A + s) << 8);
    for (int b = 2; b >= 0; b--) if (!BallGone[b] && !mem(2, path + b) && RailPos[b] >= T(0xD27D + s)) { ram[0x7BD + n] = 0x40; break; }
    ram[0xDD]--;
  }
}
/* 2:AF6E */
void UpdateObjects(void) {
  if (Phase >= 5 && !ram[0xD2]) ram[0xD2] = Phase;
  if (!ram[0xD2] && ram[0xFB]) ram[0xD2]++;
  if (ram[0xD2]) {
    for (int i = 2; i >= 0; i--) ThrowOut(i);
    if (!(ram[0xD2] & 0x80)) ram[0xD2]--;
  }
  NextObject();
  SpinSpinners();
  for (int n = 0; n < 8; n++) ram[0x648 + n] = ram[0x7BD + n] = 0;
  for (place = 3; place >= 0; place--) { CurBall = (u8)place; if (Kind[place]) kinds[Kind[place]](place); }
  ShowSpinners();
}
