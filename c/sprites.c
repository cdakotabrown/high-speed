/* Everything that is drawn with sprites, and the picture of the rolling ball. OamNext is the next free place, 0 = full. */
#include "game.h"

static u8 T(int a) { return rom8(2, a); }
/* a flipper or its frame shakes for a while after a hit */
static int Shake(int i) { if (!ram[0xDA + i]) return 0; ram[0xDA + i]--; return FrameCount >> 1 & 3; }                /* 2:AE14 */

/* 2:ABEB */
static void DrawUpperFlipper(u8 dx, u8 dy) {
  int pic = FlipUpper & 0x80 ? (PadHeld & 0x80 ? 4 : 3) : FlipUpper >> 1;                    /* a broken one hangs down */
  u8 y = T(0xADD6 + pic);
  while (OamNext && T(0xADDB + y)) {
    if (T(0xADDB + y) >= dy) {
      u8 *s = &OamPage[OamNext];
      s[0] = T(0xADDB + y) - dy; s[1] = T(0xADDC + y); s[2] = T(0xADDD + y); s[3] = T(0xADDE + y) - dx;
      OamNext += 4;
      if (!OamNext) return;
    }
    y += 4; if (!y) return;
  }
}
/* 2:AC3B. 0 = left, 1 = right: the same picture, mirrored */
static void DrawLowerFlipper(int i) {
  int k = Shake(i);
  u8 y0 = T(0xAE21 + k), mirror = T(0xACFC + i), x0;
  int e = mirror + 1; x0 = (u8)((u8)e + T(0xAE25 + k) + (e >> 8));
  x0 = i ? x0 - NudgeX : x0 + NudgeX;
  u8 plus = T(0xACFE + i), attr = T(0xAD00 + i) | T(0xAD02 + FlipperIced[i]), f = FlipLeftRight[i];
  if (f & 0x80) f = PadHeld & T(0xAD0A + i) ? 8 : 6;
  f >>= 1;
  u8 count = T(0xAD05 + f), pic = T(0xACF7 + f), drop = 0, hurt = FlipperHurt[i];
  if (hurt & 0x80) return;                                     /* gone */
  if (hurt) {                                                  /* it falls out of the table in 32 steps */
    if (hurt == 0x21) { FlipperHurt[i] = 0xFF; return; }
    if (FrameCount & 1) FlipperHurt[i]++;
    hurt = FlipperHurt[i];
    u8 p = T(0xAD0B + hurt);
    count = T(0xAD35 + p); pic = T(0xAD2D + p); drop = T(0xAD3C + hurt);
  }
  e = drop + 8; y0 = (u8)((u8)e + y0 + (e >> 8));
  for (; OamNext && count; count--, pic++, OamNext += 4) {
    u8 *s = &OamPage[OamNext];
    s[0] = T(0xAD5E + pic) + y0; s[1] = T(0xAD86 + pic); s[2] = attr; s[3] = ((u8)(T(0xADAE + pic) - x0) ^ mirror) + plus;
  }
}
/* 2:ABBE. If there are too many sprites on a line, the console leaves out the last ones: so they change places. */
void DrawFlippers(void) {
  int k = Shake(2);
  u8 dx = T(0xAE25 + k) + NudgeX, dy = T(0xAE21 + k) + CameraY[0];
  if (FrameCount & 2) DrawUpperFlipper(dx, dy);
  DrawLowerFlipper(FrameCount & 1); DrawLowerFlipper((FrameCount ^ 1) & 1);
  if (!(FrameCount & 2)) DrawUpperFlipper(dx, dy);
  DrawParticles();
}

/* 2:AE34. Up to 16 stars or splinters that fly apart: they slow down sideways and fall. Half of them move in each frame.
 * $01B0: bit 0 flies left, bit 1 flies up, bits 2-3 whole pixels sideways, bits 4-5 whole pixels down, bit 7 heavy. */
void DrawParticles(void) {
  u8 turn = FrameCount << 3 & 0xC0; ram[0x2D] = turn;            /* PlaySpeech finds that there, see sound.c */
  ram[0xF4] = 0;
  for (int i = 15; i >= 0; i--) {
    u8 pic = ram[0x7D5 + i], *mode = &ram[0x1B0 + i], *vx = &ram[0x6B9 + i], *vy = &ram[0x6C9 + i], *x = &ram[0x140 + i], *xs = &ram[0x150 + i], *y = &ram[0x160 + i], *ys = &ram[0x170 + i];
    if (!pic) continue;
    ram[0xF4] = pic;
    u8 at = OamNext;
    if (at) {
      u8 k = ram[0x7C5 + i], *s = &OamPage[at];
      s[1] = pic; s[3] = *x; s[0] = *y; s[2] = k & 0x80 ? k & 0x43 : (k & 0x43) ^ turn;
    }
    if ((i & 1) == (FrameCount & 1)) {
      u8 whole = *mode >> 2 & 3; int t; bool gone = false;
      if (*mode & 1) { t = *xs - *vx; *xs = (u8)t; t = *x - whole - (t < 0); gone = t < 0; } else { t = *xs + *vx; *xs = (u8)t; t = *x + whole + (t >> 8); gone = t > 255; }
      if (!gone) {
        *x = (u8)t;
        bool rises = false;
        if (*mode & 2) {
          t = *vy - 14; if (t < 0) { *mode &= 0xCD; t = 0; }
          *vy = (u8)t; t = *ys - *vy; *ys = (u8)t; t = *y - (t < 0);
          if ((u8)t) { rises = true; *y = (u8)t; }
        }
        if (!rises) {
          t = *vy + (*mode & 0x80 ? 0x27 : 0x12);
          if (t > 255) {
            u8 m = *mode + 0x10;                               /* ADC with the carry: + $0F + 1 */
            if (!(m & 0x30)) { t = 0xFF; m -= 0x10; }
            *mode = m;
          }
          *vy = (u8)t; t = *ys + *vy; *ys = (u8)t; t = *y + (*mode >> 4 & 3) + (t >> 8);
          if (t > 255) gone = true; else *y = (u8)t;
        }
      }
      if (gone) ram[0x7D5 + i] = 0;
      else {
        t = *vx - 14; *vx = (u8)t; t = whole - (t < 0);
        if (t < 0) { *vx = 0; t = 0; }
        *mode = (*mode & 0xF3) | (u8)(t << 2);
      }
    }
    if (at) OamNext += 4;
  }
}

/* 4:A299. Plunger rod, spring and knob: ten sprites, from place 1 on */
void DrawPlunger(u8 pull) {
  u8 at = 4, y = (u8)((pull & 0xFC) * 3);
  for (int i = 0; i < 3; i++, at += 4, y += 4) { for (int k = 0; k < 3; k++) OamPage[at + k] = rom8(4, 0xA34B + y + k); OamPage[at + 3] = rom8(4, 0xA34B + y + 3) - ScrollX; }
  u8 down = (u8)((pull >> 1) + 0xDA);
  for (int i = 0; i < 20; i += 4, at += 4) { OamPage[at] = rom8(4, 0xA334 + i) + down; OamPage[at + 1] = rom8(4, 0xA335 + i); OamPage[at + 2] = 3; OamPage[at + 3] = rom8(4, 0xA337 + i) - ScrollX; }
  for (int i = 0; i < 8; i += 4, at += 4) { for (int k = 0; k < 3; k++) OamPage[at + k] = rom8(4, 0xA32C + i + k); OamPage[at + 3] = rom8(4, 0xA32C + i + 3) - ScrollX; }
  OamNext = at;
}

/* ---- objects: C:A071 ------------------------------------------------------------------------------------------------------
 * The rules leave a list of up to eight pictures: number $0648, x $0650, y $0658, mirrored $0660, colours $0668, layer $07BD.
 * A picture starts with its middle (x, y), then comes tile, x, y, attributes for each sprite, and a 0. */
static u8 P(int a) { return mem(12, (u16)a); }
static bool DrawList(u8 layer);
/* the sprites of one picture; false: the sprite list is full, nothing more is drawn */
static bool DrawParts(u16 from, u8 x, u8 y, bool mirrored, u8 colours, u8 floor) {
  if (mirrored) { int t = x - 8; t = (u8)t - ScrollX - (t < 0); x = (u8)(t + P(from)); colours ^= 0x40; }
  else x = x - P(from) - ScrollX;
  for (u8 i = 2; P(from + i); i += 4) {
    u8 *s = &OamPage[OamNext];
    s[1] = P(from + i); s[3] = mirrored ? x - P(from + (u8)(i + 1)) : x + P(from + (u8)(i + 1));
    int sy = (u8)(y + P(from + (u8)(i + 2)));
    if (sy >= floor) continue;
    s[0] = (u8)sy; s[2] = P(from + (u8)(i + 3)) ^ colours;
    OamNext += 4;
    if (!OamNext) return false;
  }
  return true;
}
static bool DrawPicture(int slot, u16 from, u8 y) {
  u8 number = ram[0x648 + slot], floor = SpriteFloor, x = ram[0x650 + slot];
  if (!OamNext) return false;
  if (SpriteFloor != 0xF8) {
    if (ram[0x658 + slot] >= 0xF8) { y = ram[0x658 + slot] - 0xF8 + 0x8C; floor = 0xF8; }
    else if (y >= SpriteFloor) return true;
  }
  bool mirrored = ram[0x660 + slot] & 0x80;
  if (number == 6 && !mirrored) {                              /* turns: 0680 picks the view */
    x = x - P(from);
    from = (u16)(P(0xA67A + ram[0x680]) | P(0xA67B + ram[0x680]) << 8);
    x = x + P(from);
  }
  return DrawParts(from, x, y, mirrored, ram[0x668 + slot], floor);
}
/* C:A033. The hand that picks letters for a name */
void DrawCursor(void) {
  int n = 0x38;
  ram[0xDD] = ram[0x7BD] = 0;
  if (PlungerPull) PlungerPull--; else n = 0x1C + (PlungerRelease >> 2 & 1);
  if (DrawParts((u16)(P(0xA1B8 + n) | P(0xA263 + n) << 8), ram[0x70], ram[0x71], ram[0x72] & 0x80, 1, 0xF8)) ram[0xDD] = 0xFF;
}
static bool DrawList(u8 layer) {
  while (!(--ram[0xDD] & 0x80)) {
    int slot = ram[0xDD]; u8 n = ram[0x648 + slot];
    if (ram[0x7BD + slot] != layer || !n) continue;
    u16 from = (u16)(P(0xA1B8 + n) | P(0xA263 + n) << 8);
    u8 y = ram[0x658 + slot] - P(from + 1);
    if (n >= 0x90 && n < 0x9D) {                               /* what is drawn from here on shows only in the upper half */
      u8 first = OamNext;
      if (DrawPicture(slot, from, y - ScrollY)) DrawList(layer);
      if (first) for (u8 s = first; ; ) { if (OamPage[s] & 0x80) OamPage[s] = 0xF8; s += 4; if (!s || s == OamNext) break; }
      return true;
    }
    if (y < ScrollY) continue;
    if (!DrawPicture(slot, from, y - ScrollY)) return false;
  }
  return true;
}
void DrawObjects(u8 layer) {
  ram[0xDD] = 8;
  DrawList(layer);
  /* C:B0B5. Object $15 is made of four tiles of its own. */
  if (!OamNext || OamNext >= 0xF4) return;
  for (int i = 3; i >= 0; i--) {
    if (ram[0x67B + i] != 0x15) continue;
    u8 x = ram[0x673 + i], y = ram[0x677 + i], tile = ram[0x67F + i] * 4 + 0x87 + (ram[0x67F + i] >> 6 & 1), attr = FrameCount >> 2 & 3;
    static const u8 dx[4] = { 8, 0, 8, 0 }, dy[4] = { 0, 0, 8, 8 };
    for (int k = 0; k < 4; k++) { u8 *s = &OamPage[OamNext + k * 4]; s[0] = y + dy[k]; s[1] = tile + k; s[2] = attr; s[3] = x - dx[k]; }
    OamNext += 16;
    return;
  }
}

/* ---- the rolling ball: C:B120 ---------------------------------------------------------------------------------------------
 * A ball is 16 x 16 pixels, and there are pictures of it for each position, so that the reflection stays while it rolls. What
 * of the table lies above the ball is cut out: 2 bytes for each line, at $0188-$01A7. One ball is made per frame.
 * The original writes the shifting code into memory ($0740) and lets the stack pointer run through the masks. */
void CopyMaskCode(void) { for (int i = 0; i < 0x29; i++) ram[0x740 + i] = P(0xB2F9 + i); }                            /* C:BB44 */

enum { SPINNING = 0x59 };
static int BallView(int b) {                                   /* number of the picture; bit 8: not cut out */
  u8 line = (u8)(((BallPage[b] << 8 | BallY[b]) - 0xE0) >> 1) & 0xE0;
  int view = (line >> 1) + (BallX[b] >> 1 & 15), spin = (FrameCount >> 3 & 3) + SPINNING;
  if (!(PathSink[b] & 0x80)) return P(0xBBC3 + (PathSink[b] >> 4));
  if (!(PathCrash[b] & 0x80)) {
    if (ram[0x67D] == 0x22) { if (PathCrash[b]) PathCrash[b]--; } else if (PathCrash[b] != 0x1F) PathCrash[b]++;
    return view;
  }
  if (!(PathChopper[b] & 0x80)) {
    u8 h = PathChopper[b];
    if (ram[0x675] == 0x78 && ram[0x689] & 0x80) { if (h && --PathChopper[b]) PathChopper[b]--; }
    else if (h != 0x1F) PathChopper[b]++;
    return P(0xB22D + (h >> 3)) | 0x100;
  }
  if (!(CarriedBy[b] & 0x80) || !(PathCarried[b] & 0x80)) return spin;
  if (PathEffect[b] & 0x80) return view;
  if (PathEffect[b] == 0) return P(0xB220 + (EffectTimer[b] >> 2));
  if (PathEffect[b] == 1) return (u8)((EffectTimer[b] >> 3) + 0x5D);
  return spin;
}
/* Does this part of the table lie above the ball now? Depends on the ramp the ball is on. */
static bool Covers(int b, u8 when) {
  switch (when) {
    case 1: return PathLock[b] == 0;
    case 2: return PathLock[b] == 1;
    case 3: return PathLock[b] == 2;
    case 4: return PathLock[b] == 3;
    case 5: return PathLock[b] == 2 && RailPos[b] < 0x1C;
    case 6: return PathLock[b] == 4;
    case 7: return PathLock[b] == 4 && RailPos[b] < 0x25;
    case 8: return !(PathCrash[b] & 0x80);
  }
  return true;
}
void DrawBallPicture(void) {
  int b = BallOrder >> 1, tries = 0;
  while (BallGone[b]) { if (++tries == 3) return; b = b >= 2 ? 0 : b + 1; }
  ram[0x86] = (u8)(b << 6); CurBall = (u8)b;
  int view = BallView(b);
  u16 pic = (u16)(P(0xB231 + (u8)view) | P(0xB295 + (u8)view) << 8);
  ram[0x67] = (u8)pic; ram[0x68] = pic >> 8;
  if (view & 0x100) { for (int i = 0; i < 64; i++) PlungerDial[i] = P(pic + i); return; }
  ram[0x69] = (u8)(pic + 8); ram[0x6A] = (u16)(pic + 8) >> 8;

  /* which mask tiles lie under the three columns the ball touches */
  u8 *tile = &ram[0x770], *page = &ram[0x779];
  for (int i = 0; i < 9; i++) { tile[i] = 0; page[i] = 0xD6; }
  int top = (BallPage[b] - 1) * 256 + BallY[b] - 8;
  u8 row = (u8)(top >> 3), low = top & 7, left = BallScreenX[b] - 8, col = left >> 3;
  for (int c = 0; c < 3; c++, col = (col + 1) & 31) {
    u16 list = (u16)(P(0xB4F3 + col) | P(0xB511 + col) << 8);
    for (u8 y = 0; ; y += 3) {
      ram[0x54] = y;
      if (row >= P(list + y)) continue;
      u8 piece = P(list + (u8)(y + 1));
      if (piece & 0x80) break;
      u8 first = P(list + y) - P(0xBAF7 + piece);
      if (first > row || !Covers(b, P(list + (u8)(y + 2)))) continue;
      if (P(list + (u8)(y + 2)) == 8) piece = (PathCrash[b] >> 2) + 0x45;
      u16 from = (u16)(P(0xB645 + piece) | P(0xB692 + piece) << 8);
      for (int r = 0; r < 3; r++) { tile[c + r * 3] = P(from + (u8)(row - first) + r); page[c + r * 3] = P(0xB6DF + piece); }
      break;
    }
  }
  /* two tables per shift: what stays in a byte, and what moves over into the next one */
  u8 shift = P(0xB322 + (left & 7)) + 0xC6;
  ram[0x74B] = ram[0x758] = shift; ram[0x745] = ram[0x752] = shift + 8;
  u8 *mask = &ram[0x188];
  int n = 0, r = 0;
  for (int line = low; ; r += 3, line = 0) {
    u16 at[3]; for (int i = 0; i < 3; i++) at[i] = (u16)((page[r + i] << 8) + tile[r + i] * 8);
    static const u8 operand[4] = { 1, 7, 14, 20 }, from[4] = { 0, 1, 1, 2 };
    for (int i = 0; i < 4; i++) { ram[0x740 + operand[i]] = (u8)at[from[i]]; ram[0x741 + operand[i]] = at[from[i]] >> 8; }
    ram[0x66] = (u8)r;
    for (; line < 8 && n < 16; line++, n++) {
      u8 m[3]; for (int i = 0; i < 3; i++) m[i] = P(at[i] + line);
      mask[31 - n * 2] = P(((shift + 8) << 8) + m[0]) | P((shift << 8) + m[1]);
      mask[30 - n * 2] = P(((shift + 8) << 8) + m[1]) | P((shift << 8) + m[2]);
    }
    if (n == 16) break;
  }
  for (int y = 0; y < 8; y++) for (int plane = 0; plane < 2; plane++) {
    int p = plane * 8;
    static const u8 quarter[4] = { 0x00, 0x10, 0x20, 0x30 }, first[4] = { 31, 30, 15, 14 };
    for (int q = 0; q < 4; q++) PlungerDial[p + quarter[q] + y] = P(pic + p + quarter[q] + y) & mask[first[q] - y * 2];
  }
}
