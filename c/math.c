/* The ball's arithmetic. A ball has two descriptions of its movement and the game converts between them:
 *   velocity  BallVX/VY 8.8 pixels per frame, always positive, with BallLeft and BallUp as signs - used to move
 *   polar     BallAngle (256 steps, 0 up, $40 right, $80 down, $C0 left) and BallSpeed (1/32 pixel per frame) - used to bounce */
#include "game.h"

enum { SINE = 0x8000, ARCTAN = 0x8100 };               /* bank 14; sine is |sin| with $7F = 1.0 */

/* F:FA3E (the same again at 3:C7B6). A 24-bit shift register, mixed with the buttons and the frame counter. */
u8 NextRandom(void) {
  u8 r = Random[0];
  int feedback = (r >> 6 ^ r >> 3) & 1;                 /* the ROM gets this xor out of an addition */
  int carry = Random[2] >> 7;
  Random[2] = (u8)(Random[2] << 1 | feedback);
  int carry2 = Random[1] >> 7;
  Random[1] = (u8)(Random[1] << 1 | carry);
  carry = r >> 7;
  r = (u8)((u8)(r << 1 | carry2) + 1);
  const u8 mix[4] = { PadHeld, PadPressed, FrameCount, 0x0D };
  for (int i = 0; i < 4; i++) { int s = r + mix[i] + carry; r = (u8)s; carry = s >> 8; }
  return Random[0] = r;
}

/* 1:C768. Both speeds are doubled until the larger fills four bits; the 16x16 table then gives the angle within a quarter. */
u8 QuarterAngle(u16 vx, u16 vy) {
  for (int i = 0; i < 11 && !((vx | vy) & 0x0800); i++) { vx <<= 1; vy <<= 1; }
  return rom8(14, ARCTAN + (u8)((vx >> 8) << 4 | vy >> 8));
}
u8 VelocityAngle(int b) {
  u8 q = QuarterAngle((u16)(get16(BallVXLo, BallVXHi, b) << 1), (u16)(get16(BallVYLo, BallVYHi, b) << 1));
  if (BallLeft[b]) return BallUp[b] ? 0xC0 | q : (u8)(0xBF - q);
  return BallUp[b] ? (u8)(0x3F - q) : 0x40 | q;
}

/* 1:C7A5. Speed = sqrt(vx^2 + vy^2), one bit at a time (the ROM has tables of squares and the loop written out 8 times).
 * A ball that has not moved since its last bounce keeps only its sideways part. */
void VelocityToSpeed(int b) {
  u8 vx = (u8)(get16(BallVXLo, BallVXHi, b) >> 3);
  u8 vy = WasFree[b] ? (u8)(get16(BallVYLo, BallVYHi, b) >> 3) : 0;
  u16 sum = (u16)(vx * vx + vy * vy);
  u8 root = 0;
  for (int bit = 0x80; bit; bit >>= 1) if (sum >= (root | bit) * (root | bit)) root |= (u8)bit;
  BallSpeed[b] = root;
}

/* F:EBE1 */
void AngleToVelocity(int b) {
  u8 a = BallAngle[b], s = BallSpeed[b];
  set16(BallVXLo, BallVXHi, b, (u16)(s * rom8(14, SINE + a) >> 4));
  BallLeft[b] = a >= 0x80;
  set16(BallVYLo, BallVYHi, b, (u16)(s * rom8(14, SINE + (u8)(a + 0x40)) >> 4));
  BallUp[b] = a < 0x40 || a >= 0xC0;
}

/* Speeds one axis up towards a side, or slows it down and turns it round. */
static void Push(int b, u8 *lo, u8 *hi, u8 *sign, bool with, u8 amount, u8 max) {
  u16 v = get16(lo, hi, b);
  if (with) {
    v = (u16)(v + amount);
    if (v >> 8 >= max) v = (u16)(max << 8);
  } else if (v >= amount) v = (u16)(v - amount);
  else { v = (u8)(amount - v); sign[b] ^= 1; }
  set16(lo, hi, b, v);
}
void PushDown(int b, u8 n) { Push(b, BallVYLo, BallVYHi, BallUp, !BallUp[b], n, MaxVY); }          /* 1:D953 */
void PushRight(int b, u8 n) { Push(b, BallVXLo, BallVXHi, BallLeft, !BallLeft[b], n, MaxVX); }     /* 1:D9DD */
void PushLeft(int b, u8 n) { Push(b, BallVXLo, BallVXHi, BallLeft, BallLeft[b] != 0, n, MaxVX); }  /* 1:D9E4 */

/* 1:DAAC, 1:DACC. Rolling down a slope: a ball that already goes that way gets at least `n` and `n` more;
 * one that comes the other way is slowed by only half of it. */
static void AtLeast(int b, u8 n) { if (!BallVXHi[b] && BallVXLo[b] < n) BallVXLo[b] = n; }
void RollRight(int b, u8 n) { if (BallLeft[b]) PushRight(b, n >> 1); else { AtLeast(b, n); PushRight(b, n); } }
void RollLeft(int b, u8 n) { if (!BallLeft[b]) PushLeft(b, n >> 1); else { AtLeast(b, n); PushLeft(b, n); } }

/* 1:DA31. Once a frame for a ball on the table: gravity is 9/256 pixel per frame, each frame. After a ramp it is switched
 * off for a while; a fast ball gets it back later. (The ROM also takes a sideways friction off here, but the constant is 0.) */
void GravityStep(int b) {
  if (!NoGravity[b]) { PushDown(b, 9); return; }
  u8 used = (u8)(MaxVX - BallVXHi[b]);
  NoGravity[b] = NoGravity[b] >= used ? NoGravity[b] - used : 0;
}
