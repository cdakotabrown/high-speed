/* Tile sets, screens and letters out of the ROM. The tables that say what goes where are in banks 4-7. */
#include "game.h"

static u8 T(int a) { return romp(4, a); }

/* F:F9DE, 4:ACBD. Copies tiles from picture ROM into the 8 KiB of picture memory. The list of the tiles is itself a tile. */
void LoadTiles(u8 bgBanks, u8 set) {
  SetBgBanks(bgBanks);
  u8 base = set == 2 ? 0 : 0x20, count = T(0xAD91 + set);
  u16 to = rom16(4, 0xAD7B + set * 2);
  SetSpriteBanks(0x24);
  hw_read(PPUSTATUS); PpuAt((u16)(0x1000 | (u8)(set << 1))); hw_read(PPUDATA);
  u16 from = hw_read(PPUDATA); from |= hw_read(PPUDATA) << 8;
  do {
    u8 tile[16];
    SetSpriteBanks((u8)((from >> 8 & 0x70) >> 2) + base);
    hw_read(PPUSTATUS); PpuAt((u16)((from & 0x0FFF) | 0x1000)); hw_read(PPUDATA);
    for (int i = 0; i < 16; i++) ram[0x62C + 15 - i] = tile[i] = hw_read(PPUDATA);
    PpuAt(to); for (int i = 0; i < 16; i++) PpuPut(tile[i]);
    from += 16; to += 16; hw_spend(200);
  } while (--count);
}

/* 5:C865. Letters are stored as ASCII */
static u8 Letter(u8 c) {
  switch (c) { case '/': case ',': return 0x58; case '.': return 0x55; case '&': return 0x56; case ' ': return 0; case '-': return 0x57; }
  return c >= 'A' ? c - 7 : c;
}
/* F:FAB3, 5:C7DD. Puts one of the ready-made pieces on the screen: a block of tiles, a text, or a run-length packed strip.
 * Returns the number of the next piece. */
u8 PutPicture(u8 n) {
  u8 width = T(0xC89A + n), kind = T(0xC8B9 + n), y = 0, rows = kind & 0x3F;
  u16 to = (u16)(T(0xC8D8 + n) | T(0xC8F7 + n) << 8), from = (u16)(T(0xC916 + n) | T(0xC935 + n) << 8);
  do {
    hw_read(PPUSTATUS); PpuAt(to);
    u8 left = width;
    if (!(kind & 0x80) && kind & 0x40) {
      for (;;) {
        u8 count = mem(4, from + y++), tile = mem(4, from + y++);
        do { PpuPut(tile); if (!--left) return n + 1; } while (--count);
      }
    }
    do {
      u8 c = mem(4, from + y++);
      if (kind & 0x80) PpuPut(Letter(c)); else { PpuPut(c); if (!y) from += 256; }
    } while (--left);
    to += 32;
  } while (--rows);
  return n + 1;
}
u8 PutPictures(u8 n, u8 count) { do n = PutPicture(n); while (--count); return n; }                                 /* F:EF6B */
void PutTwoPictures(void) { PutPicture(PutPicture(3)); }                                                            /* 1:D7E6 */

/* 6:A445, A448, A44B. Letters of 8 bytes become tiles of 16: in the lower colour plane, the higher one, or both */
void LoadGlyphs(u8 n, u8 planes) {
  u16 from = rom16(6, 0xA4CB + n); u8 count = romp(6, 0xA4CB + n + 4);
  ram[0x44] = planes;
  hw_read(PPUSTATUS); PpuAt((u16)(romp(6, 0xA4CB + n + 2) << 8 | romp(6, 0xA4CB + n + 3)));
  do {
    if (planes == GLYPH_HIGH) for (int i = 0; i < 8; i++) PpuPut(0);
    for (int i = 0; i < 8; i++) PpuPut(mem(6, from + i));
    if (planes == GLYPH_LOW) for (int i = 0; i < 8; i++) PpuPut(0);
    if (planes == GLYPH_BOTH) for (int i = 0; i < 8; i++) PpuPut(mem(6, from + i));
    from += 8;
  } while (--count);
}
/* 2:A6C7. The table: 38 rows of 32 tiles over both screens */
void PutTablePicture(void) {
  int from = 0xA6FE;
  PpuAt(0x2280); for (int i = 0; i < 10 * 32; i++) PpuPut(rom8(2, from++));
  PpuAt(0x2800); for (int i = 0; i < 28 * 32; i++) PpuPut(rom8(2, from++));
}

/* ---- parts of the table's picture change while the game goes on ----------------------------------------------------------------
 * $BC says which: with bit 7 it is new, $FF nothing. Ends with $C6 = the part that is ready. One tile per two frames is copied
 * (SendTransfer does the last step), from the picture ROM or from a PRG bank. Parts $12, $14: single tiles of a screen. */
#define Part     ram[0xBC]
#define FromLo   ram[0xBD]
#define FromHi   ram[0xBE]
#define ToLo     ram[0xBF]
#define ToHi     ram[0xC0]
#define PartLeft ram[0xC1]
#define Writing  ram[0xF1]                              /* bit 7: write in the next frame, else read */
static u8 P(int a) { return romp(2, a); }
static void NoPart(void) { ToLo = 0; ToHi = 0x10; Writing = 0x80; }                                                  /* 2:A2CE */
static void PartReady(void) { ram[0xC6] = Part; Part = 0xFF; NoPart(); }                                             /* 2:A27B */
static void TileFromRom(void) { if (FromHi & 0x80) for (int i = 0; i < 16; i++) ram[0x782 + i] = P((FromHi << 8 | FromLo) + i); }   /* 2:A286 */
static void EightTiles(void) {                                 /* 2:A30A */
  u16 from = (u16)(FromHi << 8 | FromLo), at = rom16(2, from);
  for (int i = 0; i < 8; i++, at += 8) { ram[0x7A5 + i] = Part == 0x14 ? 0 : P(from + 2 + i); ram[0x7AD + i] = (u8)at; ram[0x7B5 + i] = (u8)(at >> 8); }
}
static void Add(u8 *lo, u8 *hi, int n) { int v = (*hi << 8 | *lo) + n; *lo = (u8)v; *hi = (u8)(v >> 8); }
void MovePictureParts(void) {                                  /* 2:A234 */
  if (Part == 0xFF) { NoPart(); return; }
  if (Part & 0x80) {
    int t = Part &= 0x7F;
    FromLo = P(0xA349 + t); FromHi = P(0xA34A + t); Writing = FromHi & 0x80; ToLo = P(0xA385 + t); ToHi = P(0xA386 + t);
    ram[0xF3] = P(0xA3DF + (t >> 1)); PartLeft = P(0xA3C1 + (t >> 1));
    if (t >> 1 == 9 || t >> 1 == 10) EightTiles(); else TileFromRom();
    return;
  }
  if (!(FromHi & 0x80)) {
    if (Writing ^= 0x80) return;
    if (Part == 0x10 && PartLeft == 0x11) { FromLo = 0x3D; FromHi = 0xA5; ToLo = 0x70; ToHi = 0x18; Writing = 0x80; }        /* the last ones are one empty tile */
    else { Add(&FromLo, &FromHi, 16); Add(&ToLo, &ToHi, 16); }
  } else if (Part == 0x12 || Part == 0x14) {
    if ((FrameCount & 3) != 3) return;
    Add(&FromLo, &FromHi, Part == 0x12 ? 10 : -10);
    if (--PartLeft) EightTiles(); else PartReady();
    return;
  } else { if (Part != 0x10) Add(&FromLo, &FromHi, 16); Add(&ToLo, &ToHi, 16); }
  if (--PartLeft) TileFromRom(); else PartReady();
}
