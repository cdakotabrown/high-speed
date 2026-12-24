/* The bonus stages. $06AD says which kind:
 *   0    a gallery: the player shoots twelve balls at up to 31 figures; each one that is hit counts
 *   $FF  a race: four cars drive round a track, up to three balls are hit into them with a pair of flippers
 *   1    the prize: a number is shown that runs down into points
 * The table's screen is wiped away column by column, the stage comes in the same way. $07B2 is the act: negative = play, 0 = the
 * time is over, 1-4 the bonus is counted, 5 the picture scrolls away. Memory of the balls and rails is used again here. */
#include "game.h"

#define Kind     ram[0x6AD]
#define Act      ram[0x7B2]
#define TimeLeft ram[0x7B0]
#define TimeTick ram[0x7B1]
#define ShotsLeft ram[0x7AF]
#define Aim      ram[0x7AC]
#define Level    ram[0xEF]                              /* 0, 4 .. $14: six tracks */
#define Wall     ram[0xC9]                              /* how far the doors are open */
/* shots and balls: twelve places */
#define SX       (&ram[0x740])
#define SXSub    (&ram[0x74C])
#define SY       (&ram[0x758])
#define SYSub    (&ram[0x764])
#define SVXLo    (&ram[0x770])
#define SVX      (&ram[0x77C])
#define SVYLo    (&ram[0x788])
#define SVY      (&ram[0x794])
#define SLeft    (&ram[0x7A0])                          /* 1 flies left, 0 right, $FF not used */
#define SDown    (&ram[0x68B])                          /* 0 up, 1 down, $81 bounces for the last time */
#define SScreenX (&ram[0x67F])
#define SWait    (&ram[0x3B7])
#define SFigure  (&ram[0x3E2])                          /* the figure it has hit and carries, $FF none */
#define SLow     (&ram[0x404])
#define SHold    (&ram[0x415])
#define Newest   ram[0x7AE]
#define Steered  ram[0x699]
#define FireSeen ram[0x7AD]
/* the gallery's figures */
#define Figure   (&ram[0x3EF])                          /* 0 none, 1 an obstacle, 2 a target */
#define HitBy    (&ram[0x3C3])
#define Hits     ram[0x3EE]
#define Targets  ram[0x7B3]
#define AllHit   ram[0x69A]
/* the race: four cars */
#define CX       (&ram[0x3B7])
#define CXSub    (&ram[0x3C1])
#define CY       (&ram[0x3BC])
#define CYSub    (&ram[0x3C6])
#define CWay     (&ram[0x3CA])                          /* direction it drives, and the one that is seen */
#define CSeenWay (&ram[0x3DE])
#define CSpeed   (&ram[0x3CE])
#define CTopSpeed (&ram[0x459])
#define CGoal    (&ram[0x3D2])
#define CLeg     (&ram[0x3DA])
#define CRank    (&ram[0x3D6])
#define CLap     (&ram[0x3F2])
#define CSince   (&ram[0x3F6])
#define CScreenX (&ram[0x3FA])
#define CSpin    (&ram[0x40A])
#define BState   (&ram[0x3FE])                          /* a ball: 0 none, 1 it is served, 2 in play, 3 it is gone */
#define BClock   (&ram[0x401])
#define BRest    (&ram[0x40E])
#define Serving  ram[0x407]
#define FlipMoved (&ram[0x411])
#define FlipAt   (&ram[0x413])
#define Order    (&ram[0x3E2])
#define OrderY   (&ram[0x3EA])
#define Panel    (&ram[0x445])
#define PanelHits (&ram[0x44D])
/* small sparks: 19 places */
#define SparkX   (&ram[0x645])
#define SparkY   (&ram[0x658])
#define Spark    (&ram[0x66B])
#define PrizeDigits (&ram[0x427])
#define Prize    ram[0x97]
#define Column   (&ram[0x700])
#define Digits4  (&ram[0x7B4])
#define Stale    ram[0x2C]                              /* see HitFigure */

static u8 A(int a) { return romp(0, (u16)a); }
static u8 B(int a) { return romp(4, (u16)a); }
static u8 G(int a) { return romp(8, (u16)a); }
static u8 E(int a) { return rom8(14, a); }
static u8 F(int a) { return rom8(15, a); }
static u8 AtMost(int v) { return v > 255 ? 255 : (u8)v; }
static u8 Apart(u8 a, u8 b, u8 *neg) { if (a >= b) return a - b; if (neg) *neg = 1; return b - a; }
static void Add2(u8 *hi, u8 *lo, int n) { int v = (*hi << 8 | *lo) + n; *hi = (u8)(v >> 8); *lo = (u8)v; }
static void HideAll(void) { HideSprites(4); OamPage[0] = 0xF8; }
static u8 *Sprite(u8 at) { return &OamPage[at]; }

/* 4:BEEF */
static int NextSpark(void) { if (--ram[0x67E] & 0x80) ram[0x67E] = 0x12; return ram[0x67E]; }
static void SparkAt(u8 x, u8 y, u8 tile) { int k = NextSpark(); SparkX[k] = x; SparkY[k] = y; Spark[k] = tile; }

/* ---- the doors ------------------------------------------------------------------------------------------------------------------------- */
/* 4:A083. A column of 60 tiles, run-length packed: empty tiles and $72 are followed by their number */
static void StageColumn(u8 x) {                                /* 4:A06C */
  u16 p = (u16)(B(0xA0BB + x) | B(0xA0BC + x) << 8);
  for (int n = 0; n < 60; ) {
    u8 c = mem(4, p++);
    if (c && c != 0x72) { Column[n++] = c; continue; }
    u8 count = mem(4, p++);
    do Column[n++] = c; while (n < 60 && --count);
  }
  if (!x) return;
  if (!Kind) {                                                 /* 4:A393: the figures that this gallery has */
    p = (u16)(B(0xA3D5 + x) | B(0xA3D6 + x) << 8);
    for (u8 at = 0, c; (c = mem(4, p++)); ) {
      if (!(c & 0x80)) { at += c; continue; }
      u8 f = Figure[c & 0x1F];
      if (f) Column[at] = mem(4, f == 1 ? p : p + 1);
      p += 2; at++;
    }
    return;
  }
  int t = Level >> 2;                                          /* 4:A526: the track */
  for (int k = 0; k < 2; k++) {
    int from = k ? 0xA618 + (u8)(x + B(0xA612 + t)) : 0xA8FB + x;
    p = (u16)(B(from) | B(from + 1) << 8);
    u8 at = mem(4, p++), c;
    if (at) while ((c = mem(4, p++))) Column[at++] = c;
  }
  for (u8 y = B(0xA56D + t); !(B(0xA573 + y) & 0x80); y += 3) if (B(0xA573 + y) == x >> 1) {
    u8 at = B(0xA574 + y), v = B(0xA575 + y); Column[at] = v; Column[(u8)(at + 1)] = v + 1;
  }
}
static void TableColumn(u8 x) {                                /* 2:A1E1 */
  for (int i = 0; i < 20; i++) Column[i] = 0;
  for (int i = 0; i < 38; i++) Column[20 + i] = rom8(2, 0xA6FE + (x >> 1) + 32 * i);
  Column[58] = Column[59] = 0;
}
static void SendColumn(void) {                                 /* E:8FFB */
  hw_write(PPUCTRL, 0x0C);
  u8 at = ram[0xCA + (FrameCount & 1)];
  PpuAt((u16)(0x2000 | at)); for (int i = 0; i < 30; i++) PpuPut(Column[i]);
  PpuAt((u16)(0x2800 | at)); for (int i = 30; i < 60; i++) PpuPut(Column[i]);
}
static u8 Edge(u8 at, u8 x, u8 tile, u8 attr) {                /* E:9033 */
  for (int i = 0; i < 14; i++, at += 4) { u8 *s = Sprite(at); s[0] = (u8)(6 + 16 * i); s[1] = tile; s[2] = attr; s[3] = x; }
  return at;
}
static void InitStage(void);
static void Doors(void) {                                      /* 1:D239 */
  int s = GameState == 0x40, y = (FrameCount >> 2 & 1) | ram[0xFE];
  u8 a = rom8(1, 0xDC1E + s) - Wall, b = rom8(1, 0xDC20 + s) + Wall, at = 4;
  ram[0x34] = A(0xBDFB + y); ram[0x35] = A(0xBDFD + y); ram[0x37] = A(0xBE1D + y);
  at = Edge(at, a, 0x1B, A(0xBE1B + y)); at = Edge(at, a + 8, ram[0x34], A(0xBE1B + y));
  at = Edge(at, b, 0x1B, ram[0x37]); at = Edge(at, b - 8, ram[0x35], ram[0x37]);
  HideSprites(at);
  ram[0xCA] = (u8)(0x88 - Wall) >> 3; ram[0xCB] = (u8)(0x80 + Wall) >> 3;
  if (GameState == 0x4C) {
    if (++Wall >= 0x78) { GameState = PlungerPull = 0; DrawPlunger(0); HideSprites(OamNext); OpenStageDoor(); return; }
  } else if (GameState == 0x44) {
    if (++Wall >= 0x48) { GameState = 0x48; InitStage(); HideAll(); return; }
  } else if (--Wall < 6) GameState = 0x42;
  u8 x = (u8)(ram[0xCA + (~FrameCount & 1)] << 1);
  if (GameState == 0x4C) TableColumn(x); else StageColumn(GameState == 0x44 ? x : 0);
}

/* ---- setup ------------------------------------------------------------------------------------------------------------------------------- */
static void ChooseStage(void) {                                /* 1:CA2D */
  Kind = rom8(1, 0xC9A0 + BonusStage); ram[0x697] = 0xC0;
  if (!Kind) {
    u8 y = rom8(1, 0xCBCE + ram[0xDE]);
    Targets = 0;
    for (int i = 0; i < 31; i++) { Figure[i] = rom8(1, 0xCBD6 + (u8)(y + i)); if (Figure[i] == 2) Targets++; HitBy[i] = 0xFF; }
  }
  for (int i = 0; i < 8; i++) ram[0x6A3 + i] = rom8(1, 0xCA51 + i);
  ram[0x6AC] = 0xFF; ram[0x6AB] = 0x61;
}
static void StageColours(void) {                               /* 1:CA82 */
  if (Kind && !(Kind & 0x80)) return;
  if (!Kind) {
    SendColourSet(0, 0x40, 0x20);
    for (int i = 2; i >= 0; i--) { PpuAt((u16)(0x3F00 | rom8(1, 0xCCCE + i))); PpuPut(rom8(1, 0xCCD4 + ram[0xDE]) | rom8(1, 0xCCD1 + i)); }
  } else {                                                     /* F:E0CA */
    SendColourSet(0, 0x60, 0x20);
    u8 y = (Level >> 1) + Level + (Level & 1);
    for (int i = 5; i >= 0; i--) { PpuAt((u16)(0x3F00 | F(0xE117 + i))); PpuPut(F(0xE0F3 + y++)); }
  }
  PpuAt(0x3F10);
}
static void CopyTrackTiles(void) {                             /* 8:A045. Half of the tracks are the others upside down */
  int t = Level >> 2; u16 p = (u16)(G(0xA0E8 + t) | G(0xA0EE + t) << 8), to = (u16)(mem(8, p) << 0 | mem(8, p + 1) << 8);
  u8 turn = G(0xA0E2 + t), n;
  for (p += 2; (n = mem(8, p++)) != 0xFF; to += 16) {
    hw_read(PPUSTATUS); PpuAt((u16)((n & 0x7F) << 4)); hw_read(PPUDATA);
    for (int i = 0; i < 16; i++) ram[0x610 + i] = hw_read(PPUDATA);
    PpuAt(to);
    for (int i = 0; i < 16; i++) PpuPut((n ^ turn) & 0x80 ? G(0xBD42 + ram[0x610 + i]) : ram[0x610 + i]);
  }
}
static void OpenPrize(void);
static void LoadStage(void) {                                  /* 1:C9A7: state $42 */
  StopScreen(); ClearScreens(); ChooseStage();
  if (Kind == 1) { OpenPrize(); return; }
  PutPicture(0x1A);
  ram[0x3AF] = 0; LoadTiles(0x40, 0);
  if (Kind) {
    PutPicture(0x1D);
    for (u8 x = rom8(1, 0xCDFA + (Level >> 2)), v; (v = rom8(1, 0xCE00 + x)); x += 2) { PpuAt((u16)(0x2B00 | v)); PpuPut(rom8(1, 0xCE01 + x)); }
    LoadTiles(0x44, 10); CopyTrackTiles(); LoadTiles(0x44, 3);
  } else LoadTiles(0x44, 1);
  LoadTiles(0x44, 7);
  StageColours();
  ScrollY = 0x64; SetSpriteBanks(0x40); SetBgBanks(0x44);
  StartScreenNarrow(0x44);
}
static void NoShots(void) {                                    /* 1:CE36 */
  for (int i = 0; i < 12; i++) SLeft[i] = SFigure[i] = 0xFF;
  ram[0x67E] = 0x12;
  for (int i = 0; i < 19; i++) Spark[i] = 0;
  for (int i = 0; i < 16; i++) ram[0x7D5 + i] = 0;
}
static void NoPanelTiles(void) {                               /* 0:AEB9 */
  for (int i = 0; i < 8; i++) ram[0x419 + i] = 0xC0;
  for (int i = 0; i < 6; i++) { ram[0x431 + i] = 0x20; ram[0x437 + i] = 0x28; ram[0x43D + i] = 0; }
  ram[0x443] = ram[0x444] = 7;
}
static void PlaceCars(void) {                                  /* 5:D828 */
  for (int c = 3; c >= 0; c--) {
    u8 i = (u8)c | Level; if (i >= 12) i -= 12;
    CX[c] = B(0xD89F + i); CY[c] = B(0xD8AB + i); CWay[c] = CSeenWay[c] = B(0xD8B7 + (i >> 2));
    CXSub[c] = CYSub[c] = 0x80;
    CSpeed[c] = CLeg[c] = CLap[c] = CSince[c] = BState[c] = Serving = CSpin[c] = 0;
    CRank[c] = B(0xD8BA + c); CGoal[c] = B(0xD4ED + (CRank[c] | Level));
    CTopSpeed[c] = B(0xD8BE + c) + (c == 2 ? 0 : Level >> 1);
    PanelHits[c] = ram[0x451 + c] = (Level >> 3) + 1;
  }
}
static void StageText(void) { PickTextHalf(); PickMessageText(); DrawDisplay(); }                                    /* 1:CB46 */
static void InitStage(void) {                                  /* 1:CABC */
  for (int i = 0; i <= 0xB4; i++) ram[0x3B7 + i] = 0;
  for (int i = 0; i <= 0x73; i++) ram[0x645 + i] = 0;
  for (int i = 0; i <= 0x84; i++) ram[0x740 + i] = 0;
  ChooseStage();
  if (Kind && !(Kind & 0x80)) return;
  NoShots();
  Newest = Act = Steered = AllHit = ram[0x6A1] = 0xFF;
  FireSeen = Hits = ram[0x698] = 0;
  for (int i = 0; i < 5; i++) Digits4[i] = 0;
  Aim = 0x30;
  TimeLeft = TimeTick = Kind ? 59 : rom8(1, 0xCFC0 + InBonusStage);
  ram[0x6A2] = TimeLeft >> 1; ShotsLeft = 0x50;
  ResetCountSound();
  for (int i = 0; i < 6; i++) ram[0x69B + i] = rom8(1, 0xCB4F + i);
  Message = MessageIdle = 0x1C + Player;
  StageText();
  if (Kind) { PlaceCars(); NoPanelTiles(); }
}
/* 1:CCE3. The board with the cars' places */
static void ShowBoard(void) { for (int i = 0; i < 0x50; i++) OamPage[4 + i] = rom8(1, 0xCD30 + i); }
void StageAfterPause(void) { StageColours(); if (Kind & 0x80) ShowBoard(); }
static void BackToTable(void) {                                /* 0:A3DE: state $4A */
  StopScreen(); ClearScreens(); hw_write(MMC3_MIRROR, 1);
  SendColourSet(0, 0, 0x20); for (int i = 0; i < 32; i++) Colours[i] = F(0xF8DB + i);
  Wall = 6; ram[0xCA] = ram[0xCB] = 0x80; ScrollX = 0;
  for (int i = 0; i < 60; i++) Column[i] = 0;
  SetUpTable();
  if (InBonusStage != 1) Phase = A(0xA426 + ((InBonusStage & 1) | ram[0xE9]));
  GameState = 0x4C;
}

/* ---- the title of the stage flies in ------------------------------------------------------------------------------------------------------- */
static void FlyingWord(int w) {                                /* 1:D0F2, 8:A1BC */
  u16 x0 = (u16)(ram[0x6A3 + w] | ram[0x6A5 + w] << 8), y0 = (u16)(ram[0x6A7 + w] | ram[0x6A9 + w] << 8); u8 attr = Kind ? 2 : 0;
  ram[0x34] = (u8)x0; ram[0x35] = (u8)(x0 >> 8); ram[0x36] = (u8)y0; ram[0x37] = (u8)(y0 >> 8);
  for (u8 i = rom8(1, 0xD11A + w); !(G(0xA1F6 + i) & 0x80); i += 3) {
    u8 *s = Sprite(OamNext); u16 y = y0 + G(0xA1F6 + i), x = x0 + G(0xA1F7 + i);
    s[0] = (u8)y; if (y > 255) continue;
    s[3] = (u8)x; if (x > 255) continue;
    s[1] = G(0xA1F8 + i); s[2] = attr; OamNext += 4;
  }
}
static void FlyWords(void) {                                   /* 1:D099 */
  if (ram[0x6AC]) for (int i = 0; i < 3; i++) {
    if (ram[0x6A5] == 1) {
      if (MusicPlays()) continue;
      ram[0x6A5] = 8;
      if (!Kind) MusicWanted = 11; else if (Kind & 0x80) MusicWanted = 10;
      continue;
    }
    if (!++ram[0x6A3]) ram[0x6A5]++;
    if (!ram[0x6A4]--) ram[0x6A6]--;
  }
  if (!--ram[0x6AB]) { ram[0x6AC]++; ram[0x6AB] = 0x4B; }
  FlyingWord(0); FlyingWord(1);
}
static void TrackSign(void) {                                  /* 1:DFEF, on over the end of the bank to F:E000 */
  int t = Level >> 2, k = (FrameCount >> 2 & 3) | F(0xE06E + t);
  u8 add[4] = { F(0xE09A + k) + F(0xE07A + t), F(0xE086 + t), F(0xE080 + t), F(0xE092 + k) + F(0xE074 + t) };
  ram[0x3A] = (u8)t;
  for (int i = 0; i < 0x28; i++) {
    u8 c = F(0xE0A2 + i);
    if ((i & 3) == 1 && c ^ add[1]) c ^= add[1]; else c = ((i & 3) == 1 ? 0 : c) + add[i & 3];
    OamPage[OamNext++] = c;
    if (i == 7) add[1] = F(0xE08C + t);
    if (i == 15) { add[0] = F(0xE068 + t); add[3] = F(0xE062 + t); add[1] = add[2] = 0; }
  }
}

/* ---- shots and balls ------------------------------------------------------------------------------------------------------------------------- */
/* 1:CB5F, 0:AB9B. The floor is seen from above and behind: a line that runs to the middle. */
static u8 Perspective(u8 x, u8 xsub, u8 y) {
  u16 depth = (u16)(0xD8 - y); u8 d = A(0xA599 + ((x & 0x80 ? x : 0x7F - x) & 0x7F)) - 8;
  u16 q = d ? depth / d : 0xFFFF; u8 r = d ? (u8)((depth % d) >> 8) : 0;
  Stale = (u8)q;
  return x & 0x80 ? x - (u8)q - (xsub < r) : x + (u8)q + (xsub + r > 255);
}
static void Faster(int i, u8 n) { if (Kind) n >>= 1; Stale = n; Add2(&SVX[i], &SVXLo[i], n >> 1); }
static void Slower(int i, u8 n) {
  if (Kind) n >>= 1;
  Stale = n;
  int v = (SVX[i] << 8 | SVXLo[i]) - n;
  if (v < 0) { SLeft[i] ^= 1; v = 0; }
  SVX[i] = (u8)(v >> 8); SVXLo[i] = (u8)v;
}
static void PushL(int i, u8 n) { if (SLeft[i]) Faster(i, n); else Slower(i, n); }                                    /* 5:C01D */
static void PushR(int i, u8 n) { if (!SLeft[i]) Faster(i, n); else Slower(i, n); }                                   /* 5:C026 */
static void Half(u8 *hi, u8 *lo) { u16 v = (u16)(*hi << 8 | *lo) >> 1; *hi = (u8)(v >> 8); *lo = (u8)v; }
static u8 Floor;                                        /* $36: how far down the floor is at this place */
static void Remember(void) { ram[0x36] = Floor; }

/* 4:BF12. A new shot; the button is looked at only every eighth frame. */
static void Fire(int i) {
  if (ram[0x37]) return;
  if (FrameCount & 7) { FireSeen |= PadPressed; return; }
  u8 p = FireSeen | PadPressed; FireSeen = 0;
  if (!(p & 0x80) || !(Act & 0x80) || !TimeLeft || !ShotsLeft) return;
  ShotsLeft--; ram[0x37]++;
  SX[i] = 0x80; SY[i] = 0xA9; SXSub[i] = SYSub[i] = SDown[i] = SWait[i] = 0;
  u8 c = Aim >= 0x30 ? Aim - 0x30 : 0x2F - Aim;
  SLeft[i] = Aim >= 0x30;
  u16 v = (u16)(B(0xC06F + c) << 2); SVX[i] = (u8)(v >> 8); SVXLo[i] = (u8)v;
  SVY[i] = 4; SVYLo[i] = 0xD3;
  Newest = Steered = (u8)i;
  SoundCh3 = 0x16; SoundCh2 = 0x1E;
}
/* 4:BD76. Has the shot come to a figure? The place is looked up in a map of 16 x 8 fields; which side it came from says how it
 * bounces. A slip in the original: above the figure's middle the number of the direction is not stored, and what $2C held
 * before is used. `Stale` keeps that. */
static void HitFigure(int i, u8 y, u8 oldX, u8 oldY) {
  SY[i] = y;
  if (Kind & 0x80) return;
  if (SWait[i]) { SWait[i]--; return; }
  if ((y & 15) >= 8) return;
  u8 row = B(0xC09F + (y >> 4)), base = row & 0x1F;
  if (row & 0x80) return;
  u8 c = B((row == base ? 0xC064 : 0xC0D4) + SX[i]);
  if (c & 0x80) return;
  u8 f = c + base;
  if (!Figure[f]) return;
  ram[0x3A] = f;
  u8 mx = B(0xC18C + f), my = B(0xC1AB + f), k = (SVX[i] << 8 | SVXLo[i]) >= (SVY[i] << 8 | SVYLo[i]) ? 0 : 16;
  if (SX[i] >= mx) k++;
  if (SY[i] >= my) { k += 2; Stale = k; }
  k = (u8)(((oldX >= mx) + 2 * (oldY >= my)) << 2) | Stale;
  SWait[i] = 2; SX[i] = oldX; SY[i] = oldY;
  u8 r = B(0xBECF + k);
  if (r & 0x80) {
    if (Figure[f] == 2 && HitBy[f] & 0x80) {
      HitBy[f] = (u8)i; SFigure[i] = B(0xC1CA + f); SX[i] = mx - B(0xC1E9 + f); SY[i] = my - B(0xC208 + f);
      SoundCh0 = 0x34;
      if (++Hits == Targets) { MusicWanted = 17; if (!(++ram[0xDE] & 1)) ram[0xFC] = 0; Act = AllHit = 0; }
      return;
    }
    r &= 1;
  }
  if (r) { SLeft[i] ^= 1; Add2(&SVX[i], &SVXLo[i], 0x20); return; }
  SDown[i] ^= 1;
  if (!SDown[i]) Half(&SVY[i], &SVYLo[i]);
  else if (SVY[i]) { Half(&SVY[i], &SVYLo[i]); Half(&SVY[i], &SVYLo[i]); }
}
static void Bounce(int i, u8 oldX, u8 oldY);
/* 5:C25B. A ball of the race near the flippers */
static void OverFlippers(int i, u8 y, u8 oldX, u8 oldY) {
  if (y >= Floor) { if (SX[i] & 0x80) PushL(i, 0x20); else PushR(i, 0x20); Bounce(i, oldX, oldY); return; }
  if (!SLow[i]) { HitFigure(i, y, oldX, oldY); return; }
  int side = SX[i] >> 7; u8 d = side ? 1 - SX[i] : SX[i], up = B(0xBFD8 + (FlipAt[side] >> 1));
  Floor += d < 0x6C ? 0xF0 : B(0xBF6F + (u8)(d + up)); Remember();
  if (y < Floor) {
    if (y >= 0xAC) {                                           /* between them, and down */
      SLow[i] = 0;
      if (SDown[i] & 0x80) { SVYLo[i] = SVY[i] = 1; Half(&SVX[i], &SVXLo[i]); Half(&SVX[i], &SVXLo[i]); }
    }
    HitFigure(i, y, oldX, oldY);
    return;
  }
  if (d < 0x6C || !up) { if (SX[i] & 0x80) PushL(i, 0x20); else PushR(i, 0x20); Bounce(i, oldX, oldY); return; }
  if (up == 0x16) { if (side) PushL(i, 4); else PushR(i, 4); }
  else if (d != 0x6C) { if (side) PushR(i, 0x30); else PushL(i, 0x30); }
  else { int v = (SVX[i] << 8 | SVXLo[i]) - 0x20; if (v < 0) v = 0; SVX[i] = (u8)(v >> 8); SVXLo[i] = (u8)v; }
  if (!FlipMoved[side]) { Bounce(i, oldX, oldY); return; }
  SDown[i] = SVYLo[i] = 0; SVY[i] = SHold[i] = 5;              /* hit by the flipper */
  u8 v = (SX[i] & 0x80) ^ B(0xC2F8 + d);
  for (int k = 0; k < 4; k++) if (v & 0x80) PushL(i, (u8)(v << 1)); else PushR(i, (u8)(v << 1));
}
/* 4:BD09 */
static void Bounce(int i, u8 oldX, u8 oldY) {
  int v = (SVY[i] << 8 | SVYLo[i]) - 0x200 - B(0xBD32 + (u8)(Kind + 1));
  if (SDown[i] & 0x80 || v < 0) { SDown[i] = 0x81; SVYLo[i] = 0; SVY[i] = 4; }
  else {
    SVYLo[i] = (u8)v;
    if (TimeLeft && Act & 0x80) SoundCh3 = 0x22;
    SDown[i]--; SVY[i] = (u8)(v >> 8);
  }
  if (Floor != 0xBF) { HitFigure(i, Floor, oldX, oldY); return; }
  if (TimeLeft && Act & 0x80) SoundCh3 = 0x24;
  if (Kind & 0x80) BState[i]++;
  SLeft[i] = 0xFF;
}
static void MoveShot(int i, u8 odd) {
  if (SLeft[i] & 0x80) { Fire(i); return; }
  if (!(Kind & 0x80) && !(SFigure[i] & 0x80)) return;
  if ((i & 1) == odd && SVY[i] >= 1 && !(SDown[i] & 0x80)) SparkAt(SScreenX[i], SY[i], 10);
  u8 oldX = SX[i], oldY = ram[0x46], x; bool side = false;
  u16 at = (u16)(oldX << 8 | SXSub[i]), v = (u16)(SVX[i] << 8 | SVXLo[i]);
  ram[0x45] = oldX;
  if (SLeft[i]) { at -= v; x = (u8)(at >> 8); if (x < 0x48) { SLeft[i]--; x = 0x48; side = true; } }
  else { at += v; x = (u8)(at >> 8); if (x >= 0xB8) { SLeft[i]++; x = 0xB7; side = true; } }
  SXSub[i] = (u8)at;
  if (side) {
    int s = v - (Kind ? 0x60 : 0x100);
    if (Kind ? s < 0 : (s8)(SVX[i] - 1) < 0) s = 0;
    SVX[i] = (u8)(s >> 8); SVXLo[i] = (u8)s;
  }
  SX[i] = x;
  Floor = B(0xBF56 + (x < 0x80 ? x : (u8)(1 - x))); Remember();
  if (!SDown[i]) {
    if (i == Newest && !(PadHeld & 0x80)) Newest = 0xFF;
    Stale = i == Newest ? 10 : 20;                             /* the newest one flies on longer while the button is held */
    int s = (SVY[i] << 8 | SVYLo[i]) - Stale;
    if (s < 0) { if (i == Newest) Newest = 0xFF; SDown[i]++; s = 0; }
    SVY[i] = (u8)(s >> 8); SVYLo[i] = (u8)s;
    oldY = SY[i];
    u16 y = (u16)((oldY << 8 | SYSub[i]) - s); u8 h = (u8)(y >> 8);
    SYSub[i] = (u8)y; ram[0x46] = oldY;
    if (h < 14) { Newest = 0xFF; SDown[i]++; h = 14; }
    if (!Kind) { HitFigure(i, h, oldX, oldY); return; }
    if (h < 0x98) SLow[i] = h;
    if (SHold[i]) { SHold[i]--; HitFigure(i, h, oldX, oldY); } else OverFlippers(i, h, oldX, oldY);
    return;
  }
  Add2(&SVY[i], &SVYLo[i], 20);
  u16 y = (u16)((SY[i] << 8 | SYSub[i]) + (SVY[i] << 8 | SVYLo[i])); u8 h = (u8)(y >> 8);
  SYSub[i] = (u8)y;
  if (Kind) { OverFlippers(i, h, oldX, oldY); return; }
  oldY = ram[0x46] = SY[i];
  if (h < Floor) { HitFigure(i, h, oldX, oldY); return; }
  if (SX[i] & 0x80) PushL(i, 0x20); else PushR(i, 0x20);
  Bounce(i, oldX, oldY);
}
static void Shots(void) {                                      /* 4:BB84 */
  ram[0x37] = Kind; ram[0x35] = FrameCount & 1;
  for (int i = 11; i >= 0; i--) MoveShot(i, FrameCount & 1);
  int i = Steered;                                             /* left and right bend the last one a little */
  if (i & 0x80 || (SLeft[i] | SDown[i]) & 0x80 || !(PadHeld & 0x80)) return;
  if (PadHeld & 1) PushR(i, 8); else if (PadHeld & 2) PushL(i, 8);
}
/* 5:CE5F. The clock; at the end the stage scrolls away. */
static void StageClock(void) {
  if (Act & 0x80 && TimeLeft) {
    if (!--TimeTick) { TimeTick = 0x4A; if (!--TimeLeft) { MusicWanted = 5; Act = 0; } }
    return;
  }
  if (Act == 5) {
    if (ScrollY == 0x58) { GameState = 0x4A; return; }
    NextRandom();
    u8 away = ram[0x698], n = FrameCount & 3;
    if (n < 2) {
      int r = Random[0] & 3, y = 0x10 + B(0xBF05 + r) + away;
      if (n == 1 && y < 256) SparkAt((Random[1] & B(0xBEFD + r)) + B(0xBF01 + r), (u8)y, 10);
      else SparkAt((Random[1] & 0x7F) + 0x38, 0xE4 - away, 10);
    }
    ScrollY++; ram[0x698]++;
    if (ram[0x697] != 6 && !--ram[0x697]) { GameState = 0x4A; return; }
  }
  if (ScrollX != 0x38) ScrollX++;
}
static void Gallery(void) {                                    /* 4:BB50 */
  StageClock();
  if (Act & 0x80) {
    if (ShotsLeft != 0x50 && !(FrameCount & 0x3F)) ShotsLeft++;
    if (PadHeld & 2 && Aim != 0x5F) Aim++;
    if (PadHeld & 1 && Aim != 0) Aim--;
  }
  Shots();
}
static void DrawGun(void) {                                    /* 8:A258 */
  int t = Aim >> 3, from = 0xA2C6 + G(0xA2BA + t); u8 attr = t >= 6 ? 1 : 0x41;
  for (int i = 4; i < 0x18; i++) OamPage[i] = G(0xA2A2 + i) - ((i & 3) == 3 ? ScrollX : 0);
  OamNext = 0x18;
  for (int i = 4; i < 0x14; i += 4, attr ^= 3) { OamPage[i + 1] = G(from++); OamPage[i + 2] = attr; }
}

/* ---- the present: a thing that shows up at one of two places and brings time or power ---------------------------------------------------------- */
#define Present ram[0x6A1]                              /* 0, 1 there; bit 7: just hit; $FF none */
static void DrawFour(int from, u8 dx, u8 up, u8 count) {       /* 8:A38E */
  if (OamNext) do {
    u8 *s = Sprite(OamNext);
    s[0] = G(from) - up; s[1] = G(from + 1); s[2] = (FrameCount & 3) | G(from + 2); s[3] = G(from + 3) - ScrollX + dx;
    from += 4; OamNext += 4;
  } while (OamNext && --count);
}
static void DrawPresent(void) {                                /* 8:A35D */
  u8 up = 0, p = Present;
  if (p & 0x80) {
    if (p == 0xFF) return;
    if (!--ram[0x7BA]) { Present = 0xFF; return; }
    up = (u8)(0x1F - ram[0x7BA]) >> 1;
  }
  DrawFour(0xA3D0 + (Kind ? 16 : 0), G(0xA3CE + (p & 1)), up, 4);
}
static void DrawPanelPrize(void) {                             /* 8:A304 */
  u8 y;
  if (!ram[0x458]) return;
  if (!--ram[0x458]) { ram[0x457] = 0; for (int i = 0; i < 8; i++) ram[0x7D5 + i] = 0; return; }
  if (!(y = ram[0x457])) return;
  if (!(FrameCount & 3) && y != 1) { y++; ram[0x457] = y = y == 5 ? 2 : y == 7 ? 5 : y; }
  DrawFour(0xA3D0 + G(0xA351 + y), ram[0x455], ram[0x456], G(0xA34B + y));
}
static void PresentRange(void) { ram[0x3A] = A(0xA3DB + (Present & 0x80 ? 2 : Present)) - ScrollX; ram[0x3B] = ram[0x3A] + 16; }              /* 0:AE17 */
static void MorePower(u8 n) { ram[0x3D0] = AtMost(ram[0x3D0] + n); }                                                 /* 5:D818: the player's car */
static void TakePresent(int i) {                               /* 0:AE2C */
  if (SScreenX[i] < ram[0x3A] || SScreenX[i] >= ram[0x3B]) return;
  if (Kind & 0x80) MorePower(0x80);
  else { if (!TimeLeft) return; u8 t = TimeLeft + 5; TimeLeft = t < 100 ? t : 99; }
  Present |= 0x80; ram[0x3A] = ram[0x3B] = 0xFF; ram[0x7BA] = 0x1F;
  SoundCh0 = SoundCh1 = 0x36;
}

/* ---- the count at the end ------------------------------------------------------------------------------------------------------------------------ */
static void Skip(void) { if (PadPressed) ram[0x3AF] = PadPressed; }                                                  /* 8:A8DF */
static bool Between(u8 mask) { Skip(); return !ram[0x3AF] && TimeTick & mask; }                                      /* 8:A6A5: not in this frame */
static void AddDigits(u8 x, u8 n) {                            /* 8:A610 */
  bool more;
  do { u8 *d = &ram[(0x7B4 + x) & 0x7FF], v = *d + n; more = v >= 10; *d = more ? v - 10 : v; x--; n = 1; } while (more);
}
static void CountPicture(int n) {                              /* 8:A6B9 */
  if (!n && Act < 2 && FrameCount & 1) return;
  u16 p = (u16)(G(0xA743 + n) | G(0xA752 + n) << 8);
  u8 y = mem(8, p), left = mem(8, p + 1), attr = n ? mem(8, p + 2) : G(0xA73F + (FrameCount >> 2 & 3)), c;
  for (p += 3; mem(8, p); y += 8, p++)
    for (u8 x = left; (c = mem(8, p)); x += 8, p++) {
      if (c == 1) continue;
      u8 *s = Sprite(OamNext); s[1] = c;
      if (y + ram[0x698] > 255) continue;
      s[0] = y + ram[0x698];
      if (!((u8)(x - ScrollX) & 0x80)) continue;
      s[3] = x - ScrollX; s[2] = attr; OamNext += 4;
    }
}
static void PayOut(void) {                                     /* 8:A669 */
  if (Act != 4) return;
  if (ram[0x6A2]) { ram[0x6A2]--; return; }
  ScoreAdd[2] = 0;
  u8 n = InBonusStage; Skip(); if (ram[0x3AF]) n = 8;
  do {
    int x = 3;
    while (x >= 0 && --Digits4[x] & 0x80) Digits4[x--] = 9;
    if (x < 0) { for (int i = 0; i < 4; i++) Digits4[i] = 0; Act++; return; }
    ScoreAdd[2]++;
  } while (--n);
}
static void CountAct(void) {                                   /* 8:A552 */
  int place = ram[0x3D8], stage = InBonusStage;
  if (Kind) CountPicture((u8)(place + 7)); else { CountPicture(5); CountPicture(AllHit ? 6 : 1); }
  if (Act == 1) {
    if (Kind) {
      if (Between(3)) return;
      if (ram[0x418]) { SoundCh3 = 0x0A; ram[0x418]--; AddDigits(2, 1); return; }
    } else {
      if (Between(0x1F)) return;
      if (Hits) {
        AddDigits(2, AllHit ? 1 : 5);
        int i = 0; while (HitBy[i] & 0x80) i++;
        u8 shot = HitBy[i]; HitBy[i] = 0xFF; SLeft[shot] = 0xFF;
        Hits--; SoundCh0 = 0x32;
        return;
      }
    }
    Act++;
  }
  if (Kind ? place : AllHit) { Act = 4; PayOut(); return; }
  CountPicture(G(0xA8D8 + stage));
  if (Act == 2) {
    if (Between(3)) return;
    if (TimeLeft) { TimeLeft--; if (!(TimeTick & 3)) SoundCh3 = 8; AddDigits(2, (u8)stage); return; }
    Act++;
  }
  if (Kind & 0x80) { Act = 4; PayOut(); return; }
  CountPicture(G(0xA8DB + stage));
  if (Act == 3) {
    if (Between(1)) return;
    if (ShotsLeft) { ShotsLeft--; if (!(TimeTick & 3)) SoundCh3 = 10; AddDigits(3, (u8)stage); return; }
    Act++;
    return;
  }
  PayOut();
}
static void CountStage(void) {                                 /* 8:A443 */
  if (Act) {                                                   /* 8:A4E6 */
    OamNext = 0; CountPicture(0);
    TimeTick++;
    CountAct();
    u8 at = OamNext; bool seen = false;
    CountPicture(4);
    for (int i = 0; i < 6; i++, at += 4) {
      u8 n = Digits4[i];
      if (n) seen = true;
      if (!n && !seen && i != 5) { OamPage[at] = OamPage[at + 24] = 0xF8; continue; }
      OamPage[at + 1] = G(0xA53E + n); OamPage[at + 25] = G(0xA548 + n);
    }
    return;
  }
  if (ScrollX == 0x38 && !ram[0x3AF]) {
    Skip();
    if (ram[0x3AF]) {
      SoundCh0 = 2; MusicWanted = 0; for (int c = 0; c < 16; c += 4) ram[0x481 + c] = 0;
      for (int i = 0; i < 19; i++) Spark[i] = 0;
      if (Kind) for (int i = 0; i < 3; i++) { BState[i] = 0; SLeft[i] = 0xFF; }
    }
  }
  for (int i = 11; i >= 0; i--) if (!(SLeft[i] & 0x80) && SFigure[i] & 0x80) { if (MusicPlays()) return; SLeft[i] = 0xFF; }
  if (ScrollX != 0x38 || MusicPlays()) return;
  ram[0x418] = G(0xA8D5 + ram[0x3D8]);
  if (ram[0x3D8] < 2) { Level += 4; if (Level == 12 || Level == 24) ram[0xFC] = 0; }                           /* first or second: the next track */
  Act++;
}
/* 0:ADD8. True: the game stands still now */
static bool PresentAndCount(void) {
  if (Present & 0x80 && Act & 0x80 && !(FrameCount & 0x7F) && (NextRandom() & 0x1F) == 5) Present = Random[2] & 1;
  DrawPresent();
  if (Kind & 0x80) DrawPanelPrize();
  if (Act & 0x80) return Pause();
  if (ScrollX != 0x38) for (int i = 0x50; i >= 0; i -= 4) OamPage[3 + i]--;
  CountStage();
  return false;
}
static void DrawSparks(u8 at, u8 attr) {                       /* 0:A376 */
  attr |= FrameCount << 6;
  for (int i = 18; i >= 0; i--) {
    if (!Spark[i]) continue;
    u8 *s = Sprite(at); s[1] = Spark[i]; s[0] = SparkY[i]; s[2] = attr; s[3] = SparkX[i] - ScrollX;
    if (!(at += 4)) break;
  }
  HideSprites(at);
  Stale = Act == 5 ? 7 : 3;
  if (FrameCount & Stale) return;
  for (int i = 18; i >= 0; i--) if (Spark[i]) { u8 t = Spark[i] - 1; Spark[i] = t == 7 || t == 0xBD ? 0 : t; }
}
static bool GalleryFrame(void) {                               /* 0:A317 */
  Gallery(); DrawGun();
  if (PresentAndCount()) return true;
  PresentRange();
  u8 at = OamNext;
  for (int i = 11; i >= 0; i--) {
    if (SLeft[i] & 0x80) continue;
    u8 *s = Sprite(at), y = SY[i];
    s[0] = y; s[1] = SFigure[i] & 0x80 ? (u8)(y + 0x40) >> 6 : SFigure[i]; s[2] = 0;
    CurBall = (u8)i; OamNext = at;
    SScreenX[i] = Perspective(SX[i], SXSub[i], y); s[3] = SScreenX[i] - ScrollX;
    if (y >= 0x8E && y < 0x9A) TakePresent(i);
    at += 4;
  }
  DrawSparks(at, 0);
  return false;
}

/* ---- the race ------------------------------------------------------------------------------------------------------------------------------------------ */
static void PanelHit(int i, u8 base) {                         /* 5:D06E: a panel at the track has got enough */
  int k = (u8)(i + base); u8 lo = B(0xD11B + k), hi = B(0xD133 + k), gives = B(0xD163 + k), shape = B(0xD14B + k);
  u16 tiles = (u16)(B(0xD17B + shape) | B(0xD17F + shape) << 8), places = (u16)(B(0xD183 + shape) | B(0xD187 + shape) << 8);
  for (int n = 0; n < 6; n++) {
    int v = mem(4, places + n) + lo;
    ram[0x43D + n] = mem(4, tiles + n); ram[0x431 + n] = (u8)v; ram[0x437 + n] = hi + (v >> 8);
  }
  ram[0x455] = lo << 3;
  ram[0x456] = 0xF8 - ((lo & 0xE0) >> 2 | (u8)(hi << 6) | hi >> 3);
  ram[0x458] = 0x32;
  SplintersAt(shape);
  if (gives & 0x80) return;
  ram[0x457] = gives;
  if (gives == 1) { if (Act & 0x80) TimeLeft += 10; }
  else if (gives == 2) { ram[0x45B] += 3; MorePower(0x40); }
  else CSpin[0] = CSpin[1] = CSpin[3] = 0x78;                  /* the others spin */
}
static void OnePanel(int i, u8 base, u8 glow) {                /* 5:CF53 */
  CurBall = (u8)i;
  if (!Panel[i] || Panel[i] & 0x80) return;
  int k = (u8)(i + base);
  u8 room = ram[0x443] - B(0xD018 + k);
  if (room >= 0x80 && room != 0xFF) return;                    /* only 8 tiles are changed in a frame */
  if (!--Panel[i]) {
    if (--PanelHits[i]) glow = 0;
    else if (!ram[0x444]) { PanelHits[i]++; Panel[i]++; }
    else { PanelHit(i, base); Panel[i]--; SoundCh3 = 0x0E; ram[0x444] = 0; glow = 0; }
  }
  u8 x = B(0xD000 + k);
  for (u8 n = B(0xD018 + k); n; n--, x += 2) {
    u8 y = B(0xD031 + x), keep = B(0xCFEF + y), at = ram[0x443]--;
    ram[0x429 + at] = (B(0xCFE4 + y) ^ glow) & ~keep; ram[0x421 + at] = keep; ram[0x419 + at] = B(0xD030 + x);
  }
}
static void Panels(void) {                                     /* 5:CF1F */
  if (!(Act & 0x80)) return;
  u8 base = B(0xCFFA + (Level >> 2)), glow = B(0xCFE0 + (FrameCount >> 2 & 3));
  ram[0x34] = glow;
  if (FrameCount & 1) for (int i = 7; i >= 0; i--) OnePanel(i, base, glow); else for (int i = 0; i < 8; i++) OnePanel(i, base, glow);
}
/* 5:D39C. The direction from a car to its next goal, 0-255. With logarithms: E:8400, and back through E:8500. In the loop that
 * makes the numbers large, the fractions of x and y are exchanged, as in the original. */
static u8 WayToGoal(int c) {
  int g = CGoal[c];
  int dy = (CY[c] << 8 | CYSub[c]) - (B(0xD54B + g) << 8 | 0x80), dx = (CX[c] << 8 | CXSub[c]) - (B(0xD505 + g) << 8 | 0x80);
  u16 ay = (u16)(dy < 0 ? -dy : dy), ax = (u16)(dx < 0 ? -dx : dx);
  u8 y = (u8)(ay >> 8), x = (u8)(ax >> 8), yf = (u8)ay, xf = (u8)ax, a;
  for (int i = 0; i < 16 && !((x | y) & 0x80); i++) { x = (u8)(x << 1 | yf >> 7); yf <<= 1; y = (u8)(y << 1 | xf >> 7); xf <<= 1; }
  if (y == x) a = 0x80;
  else if (y > x) a = E(0x8500 + (u8)(E(0x8400 + y) - E(0x8400 + x)));
  else a = 0xFF - E(0x8500 + (u8)(E(0x8400 + x) - E(0x8400 + y)));
  if (dx < 0) return dy < 0 ? a >> 2 | 0x80 : (u8)(0xFF - a) >> 2 | 0xC0;
  return dy < 0 ? (u8)(0xFF - a) >> 2 | 0x40 : a >> 2;
}
static void NextGoal(int c) {                                  /* 5:D45A */
  CSince[c]++;
  u8 gx = B(0xD505 + CGoal[c]), gy = B(0xD54B + CGoal[c]); bool there;
  switch (B(0xD597 + (u8)(CLeg[c] + B(0xD591 + (Level >> 2))))) {
    case 0: there = CX[c] <= gx; break;
    case 1: there = CY[c] <= gy; break;
    case 2: there = CX[c] >= gx; break;
    default: there = CY[c] >= gy;
  }
  if (!there) return;
  CSince[c] = 0;
  if (B(0xD505 + CGoal[c] + 1)) { CGoal[c]++; CLeg[c]++; return; }
  CLap[c]++;
  if (Act & 0x80 && CLap[c] == 9) { MusicWanted = B(0xD824 + c); Act++; }
  CGoal[c] = B(0xD4ED + ((NextRandom() >> 2 & 3) | Level)); CLeg[c] = 0;
}
static void Steer(int c) {                                     /* 5:D2B8 */
  u8 step = CSpeed[c] >> 1; if (step >= 0x40) step = 0x40;
  u8 goal = WayToGoal(c), d = goal - CWay[c];
  if (d >= 0x80) { d = -d; CWay[c] -= d < step ? d : step; } else if (d) CWay[c] += d < step ? d : step;
  for (int i = 0; i < 3; i++) { d = goal - CSeenWay[c]; if (d) CSeenWay[c] += d >= 0x80 ? -1 : 1; }
}
static void Drive(int c) {                                     /* 5:D317 */
  u8 way = CWay[c], s = E(0x8000 + way); int v = CSpeed[c] << 3;
  int dx = s * v >> 8, dy = (u8)(0x7F - s) * v >> 8;
  Add2(&CX[c], &CXSub[c], way & 0x80 ? dx : -dx);
  Add2(&CY[c], &CYSub[c], way >= 0x40 && way < 0xC0 ? dy : -dy);
}
static void Cars(void) {                                       /* 5:D21B */
  for (int c = 3; c >= 0; c--) {
    bool spins = CSpin[c] >= 0x20;
    if (CSpin[c] == 0x20) CSpeed[c] = CTopSpeed[c] >> 1;
    if (spins) CSeenWay[c] += 12;
    if (CSpin[c]) CSpin[c]--;
    if (!spins && Act & 0x80) {
      u8 top = CTopSpeed[c];
      if (!(FrameCount & B(0xD2B4 + c)) && CSpeed[c] < top) CSpeed[c]++;
      u8 v = CSpeed[c];
      if (v && v >= top) {                                     /* too fast: it slows down and smokes */
        CSpeed[c]--;
        if (v >= 0x80 && c == 2 && !(FrameCount & 3)) SoundCh3 = 0x24;
        if (!((c + FrameCount) & 3)) SparkAt(CScreenX[c] - 2, CY[c] - 12, 0xC3);
      }
      NextGoal(c); Steer(c); Drive(c);
    }
    Order[c] = (u8)c; OrderY[c] = CY[c];
  }
}
static void CarsCollide(void) {                                /* 5:D5E7 */
  u8 out[4];
  for (int c = 0; c < 4; c++) out[c] = (CSpeed[c] & 0xC0) | CSpin[c];
  for (int c = 3; c >= 0; c--) for (int o = 3; o >= 0; o--) {
    u8 sx = 0, sy = 0;
    if (c == o || out[o] || Apart(CX[c], CX[o], &sx) >= 8 || Apart(CY[c], CY[o], &sy) >= 8) continue;
    int hit = CRank[c] >= CRank[o] ? c : o, by = hit == c ? o : c;             /* the one behind is hit, the other gets faster */
    bool sideways = CWay[by] >= 0x60 && CWay[by] < 0xE0;
    if (sideways == (hit == o)) sx ^= 1;
    CSpeed[by] += 2;
    if (CSpeed[by] & 0x80) { CSeenWay[hit] += B(0xD6B7 + 2 * sy + sx); if (CSpeed[hit] > 4) CSpeed[hit]--; }
    out[c] = out[o] = 1;
    break;
  }
}
static void SpeedUpOne(void) {                                 /* 5:D6BB */
  if (FrameCount & 0x7F) return;
  int c = NextRandom() & 3;
  if (c != 2) CSpeed[c] = AtMost(CSpeed[c] + 0x30);
}
static void RankCars(void) {                                   /* 5:D6D9 */
  u8 far[4], id[4], since[4], swaps;
  for (int c = 0; c < 4; c++) { far[c] = (u8)(CLap[c] << 4) | CLeg[c]; id[c] = (u8)c; since[c] = CSince[c]; }
#define SWAP(a) { u8 t = a[i]; a[i] = a[i + 1]; a[i + 1] = t; }
  int n = 3;
  do {
    swaps = 0;
    for (int i = 0; i < n; i++) {
      if (far[i] < far[i + 1] || (far[i] == far[i + 1] && since[i] < since[i + 1])) continue;
      SWAP(far) SWAP(id) SWAP(since) swaps++;
    }
  } while (swaps && --n);
  for (int i = 0; i < 4; i++) CRank[id[3 - i]] = (u8)i;
}
static void StageFlippers(void) {                              /* 5:D7DB, 5:D744 */
  for (int f = 1; f >= 0; f--) {
    u8 at = FlipLeftRight[f];
    if (FlipMoved[f]) FlipMoved[f]--;
    if (PadHeld & B(0xD816 + f) && Act & 0x80) { if (at != 5) { FlipMoved[f] = 3; FlipAt[f] = ++at; } }
    else if (at) at--;
    FlipLeftRight[f] = at;
    if (!FlipMoved[f]) FlipAt[f] = at;
  }
  for (int f = 0; f < 2; f++) {
    int from = 0xD78D + B(0xD787 + (FlipLeftRight[f] >> 1) + 3 * f);
    for (int i = 0; i < 3; i++, from += 4) {
      u8 *s = Sprite(OamNext); s[0] = B(from); s[1] = B(from + 1); s[2] = B(from + 2); s[3] = B(from + 3) - ScrollX; OamNext += 4;
    }
  }
}
static void BoardNumbers(void) {                               /* 1:CD00 */
  for (int c = 3; c >= 0; c--) {
    u8 at = rom8(1, 0xCD2C + CRank[c]);
    for (int i = 0; i < 5; i++) OamPage[(u8)(at + 2 + 4 * i)] = (u8)c;
    OamPage[(u8)(at + 17)] = (CLap[c] < 9 ? CLap[c] : 9) + 0xB4;
  }
}
static void DrawCar(int c) {                                   /* 0:AAC9 */
  u8 way = Level < 12 ? CSeenWay[c] : -CSeenWay[c], y = CY[c]; int size = y < 0x38 ? 0 : y < 0x5C ? 1 : 2;
  u8 pic = A(0xAB98 + size) | way >> 4, tile = A(0xAB95 + size), at = OamNext;
  u8 dx = A(0xAC0A + pic) + ScrollX, dy = A(0xAC3A + pic) + 8;
  int part = pic << 2 & 0x3C;
  CurBall = (u8)c;
  for (int i = 0; i < 4; i++) { tile += A(0xAC6A + part + i); OamPage[(u8)(at + 4 * i + 1)] = tile; OamPage[(u8)(at + 4 * i + 2)] = A(0xACAA + part + i) | (u8)c; }
  u8 x = Perspective(CX[c], CXSub[c], y);
  if (Level >= 12) { Stale = x; x = 7 - x; }
  CScreenX[c] = x -= dx; y -= dy;
  OamPage[(u8)(at + 3)] = OamPage[(u8)(at + 11)] = x - 8; OamPage[(u8)(at + 7)] = OamPage[(u8)(at + 15)] = x;
  OamPage[at] = OamPage[(u8)(at + 4)] = y - 8; OamPage[(u8)(at + 8)] = OamPage[(u8)(at + 12)] = y;
  OamNext = at + 16;
}
static void DrawRaceBall(int i) {                              /* 1:DCDC */
  u8 y = SY[i], tile = BState[i] == 2 ? (y < 0x40 ? 1 : y < 0x80 ? 2 : 3) : rom8(1, 0xDD2A + (BClock[i] >> 2 & 7));
  u8 *s = Sprite(OamNext); s[1] = tile; s[0] = y;
  CurBall = (u8)i;
  SScreenX[i] = Perspective(SX[i], SXSub[i], y); s[3] = SScreenX[i] - ScrollX; s[2] = 2;
  OamNext += 4;
}
static void DrawRace(void) {                                   /* 0:AD45. One pair is put in order per frame: what is lower is in front. */
  for (int i = 7; i > 0; i--) if (!(Order[i] & 0x80) && (Order[i - 1] & 0x80 || OrderY[i] < OrderY[i - 1])) {
    u8 t = Order[i]; Order[i] = Order[i - 1]; Order[i - 1] = t; t = OrderY[i]; OrderY[i] = OrderY[i - 1]; OrderY[i - 1] = t;
    break;
  }
  for (int i = 7; i >= 0; i--) if (!(Order[i] & 0x80)) { if (Order[i] < 4) DrawCar(Order[i]); else DrawRaceBall(Order[i] & 3); }
}
static void BallHitsCar(int i) {                               /* 1:CD8E */
  for (int c = 3; c >= 0; c--) {
    if (CSpin[c]) continue;
    if (BRest[i]) { BRest[i]--; return; }
    if (Apart(SScreenX[i] - ScrollX, CScreenX[c], 0) >= 10 || Apart(CY[c] - 8, SY[i], 0) >= 10) continue;
    SDown[i] = 1; BRest[i] = 0x14;
    if (c != 2) { SoundCh3 = 0x16; CSpin[c] = 0x64; }
    else { SoundCh3 = 0x22; if (!(CSpeed[c] & 0x80)) CSpeed[c] = AtMost(CSpeed[c] + 0x50); }
  }
}
static bool Fast(int i) { return (u8)(((SVX[i] << 8 | SVXLo[i]) + (SVY[i] << 8 | SVYLo[i])) >> 8) >= 3; }              /* 5:DA64 */
/* 5:D8C2. Bumpers and panels: half of the list each frame */
static void BallHitsPost(int i) {
  int y = B(0xDA74 + (Level >> 2)), n = B(0xDA7A + y); y += 1 + 4 * (FrameCount & 1);
  int dx, dy;
  for (;;) {
    dx = (SX[i] << 8 | SXSub[i]) - (B(0xDA7A + y) << 8 | 0x80); dy = (SY[i] << 8 | SYSub[i]) - (B(0xDA7B + y) << 8 | 0x80);
    if ((dx < 0 ? -dx : dx) < 0x800 && (dy < 0 ? -dy : dy) < 0x800) break;
    y += 8; n -= 2;
    if (n <= 0) return;
  }
  u8 kind = B(0xDA7C + y), panel = B(0xDA7D + y);
  if (kind & 0x80) {                                           /* a panel that lies on the floor */
    if (Panel[panel] & 0x80) return;
    if (Fast(i)) { Panel[panel] = 0x14; SoundCh3 = 0x18; }
    else if (FrameCount & 1) { Half(&SVX[i], &SVXLo[i]); Half(&SVY[i], &SVYLo[i]); }
    return;
  }
  if (!(panel & 0x80)) { if (Panel[panel] & 0x80) return; if (Fast(i)) { Panel[panel] = 0x14; SoundCh3 = 8; } }
  bool left = dx < 0, above = dy < 0;
  u8 ax = (u8)((left ? -dx : dx) >> 7), ay = (u8)((above ? -dy : dy) >> 7);
  bool steep = E(0x8100 + (ax << 4 | ay)) >= 0x1F;
  u8 px = B(0xDA7A + y), py = B(0xDA7B + y);
  if (!steep) { SXSub[i] = 0x80; SX[i] = left ? px - 8 : px + 8; SLeft[i] = left; Half(&SVX[i], &SVXLo[i]); return; }
  SYSub[i] = 0x80;
  if (!above) { SY[i] = py + 8; SDown[i] = 1; }
  else {
    bool pushLeft = kind == 1 || (kind != 2 && left);
    if (pushLeft == (SLeft[i] != 0)) Add2(&SVX[i], &SVXLo[i], 0x10);
    else { int v = (SVX[i] << 8 | SVXLo[i]) - 0x20; if (v < 0) { SLeft[i] ^= 1; v = 0; } SVX[i] = (u8)(v >> 8); SVXLo[i] = (u8)v; }
    SY[i] = py - 8; SDown[i] = 0;
  }
  Half(&SVY[i], &SVYLo[i]);
}
static void RaceBalls(void) {                                  /* 1:DC22 */
  Order[4] = Order[5] = Order[6] = 0xFF;
  Shots();
  for (int i = InBonusStage - 1; i >= 0; i--) {
    switch (BState[i]) {
      case 0:
        if (!Serving && Act & 0x80) { Serving++; SX[i] = 0x81; SY[i] = 0xBC; BState[i]++; BClock[i] = 0; }
        continue;
      case 1:
        if (++BClock[i] != 0x17) break;
        BState[i]++; Serving--;
        SLeft[i] = NextRandom() & 1; SDown[i] = 0; SVY[i] = SLow[i] = 3; SVYLo[i] = 0; SVX[i] = 1; SVXLo[i] = BRest[i] = 0;
        if (Act & 0x80) { SoundCh3 = 0x16; SoundCh2 = 0x1E; }
        break;
      case 2:
        BallHitsCar(i); BallHitsPost(i); PresentRange();
        if (SY[i] >= 0x7E && SY[i] < 0x8A) TakePresent(i);
        break;
      default:
        if (!--BClock[i]) { BState[i] = 0; continue; }
    }
    Order[4 + i] = (u8)i | 4; OrderY[4 + i] = SY[i] - 4;
  }
}
static bool RaceFrame(void) {                                  /* 0:AA96 */
  RaceBalls(); NoPanelTiles();
  StageClock(); Panels(); Cars();
  if (Act & 0x80) { CarsCollide(); SpeedUpOne(); }
  RankCars();
  OamNext = 0x54; StageFlippers();
  BoardNumbers(); DrawRace();
  if (PresentAndCount()) return true;
  DrawParticles();
  if (OamNext) DrawSparks(OamNext, Act & 0x80 || !Act ? 3 : 1);
  return false;
}
/* 0:A309. True: the game stands still now */
static bool StageFrame(void) {
  if (ram[0x6A5] != 8) {                                       /* 1:D045 */
    OamNext = 4;
    FlyWords();
    if (Kind & 0x80) {
      if (ram[0x6A5] == 8) { OamNext = 0x54; ShowBoard(); } else TrackSign();
      for (int c = 3; c >= 0; c--) { Order[c] = c == 2 && !(FrameCount & 0x0C) ? 0xFF : (u8)c; OrderY[c] = CY[c]; }
      DrawRace();
    }
    HideSprites(OamNext);
    return false;
  }
  if (Kind && !(Kind & 0x80)) return false;
  return Kind ? RaceFrame() : GalleryFrame();
}

/* ---- the prize ------------------------------------------------------------------------------------------------------------------------------------------ */
#define PrizeTiles (&ram[0x3B7])
static u8 Lead(u8 d) { d &= 15; if (d) { ram[0x34] = d; return d; } return ram[0x34] ? 0 : 0xFF; }                    /* F:EFB1: $FF for a leading zero */
static void WidePrizeDigit(u8 n) {                             /* 1:CECF */
  int q = ram[0x30], k = (u8)(n << 2); ram[0x30] += 2;
  PrizeTiles[q] = A(0xB27B + k); PrizeTiles[q + 1] = A(0xB27C + k); PrizeTiles[q + 16] = A(0xB27D + k); PrizeTiles[q + 17] = A(0xB27E + k);
}
static void ScoreTiles(u8 d) {                                 /* 1:CF16. 3 x 3 tiles; 10 the comma, 11 blank */
  for (int i = 8; i >= 0; i--) PrizeTiles[(u8)(rom8(1, 0xCF4C + i) + ram[0x2E])] = rom8(1, 0xCF55 + 9 * d + i);
  ram[0x2E] += d == 10 ? 1 : 3;
}
static void ScoreDigit(u8 d) { d = Lead(d); ScoreTiles(d & 0x80 ? 11 : d); }
static void ScoreComma(void) { if (ram[0x34]) ScoreTiles(10); else ram[0x2E]++; }
static void PrizeNumbers(void) {                               /* 1:CE66 */
  ram[0x34] = ram[0x30] = 0;
  for (int i = 0; i < 6; i++) {
    u8 d = Lead(PrizeDigits[i]); WidePrizeDigit(d & 0x80 ? 0x29 : d);
    if (i == 0 || i == 3) { WidePrizeDigit(ram[0x34] ? 0x24 : 0x29); ram[0x30]--; }
  }
  WidePrizeDigit(0);
  ram[0x34] = 0; ram[0x2E] = 0x20;
  u8 n[4]; for (int i = 0; i < 4; i++) n[i] = E(0x9965 + Scores[4 * Player + i]);
  ScoreDigit(n[0] >> 4); ScoreDigit(n[0]); ScoreComma(); ScoreDigit(n[1] >> 4); ScoreDigit(n[1]);
  ScoreDigit(n[2] >> 4); ScoreComma(); ScoreDigit(n[2]); ScoreDigit(n[3] >> 4); ScoreDigit(n[3]);
}
static void MoveMeter(void) {                                  /* 1:DEE9 */
  u8 hi = 4, k = ram[0x431], v = rom8(1, 0xDF52 + k);
  if (!v) hi = 0;
  int s = v + ram[0x430];
  if (s > 255) { ram[0x431] = ++k; s = 0; }
  ram[0x430] = (u8)s; ram[0x436] = hi;
  ram[0x42D] = rom8(1, 0xDF37 + k);
  if (k == 6) k = (FrameCount << 1 & 2) + 6;
  ram[0x432] = ram[0x430] >> 3 | rom8(1, 0xDF40 + k); ram[0x433] = ram[0x432] + 0x20;
  ram[0x434] = rom8(1, 0xDF49 + k); ram[0x435] = ram[0x434] + (ram[0x432] >= 0xE0);
}
static void ClearPrize(void) { for (int i = 0; i < 6; i++) PrizeDigits[i] = 0; }                                     /* 1:CE5B */
static void OpenPrize(void) {                                  /* 1:DDB2 */
  StopClearDark();
  for (int i = 0; i <= 0x80; i++) ram[0x3B7 + i] = 0;
  PutTwoPictures();
  hw_write(MMC3_MIRROR, 0); LoadTiles(0x40, 4); LoadTiles(0x40, 8);
  PutPicture(0x15); PrintTexts(0x58, 5); ReadyTiles();
  ClearPrize(); PrizeDigits[0] = Prize;
  if (BonusStage == 2) {                                       /* the last one: an extra ball, and everything begins again */
    PrintText(0x5A);
    ram[0x20 + Player] = 0xFF; ExtraBalls++; BonusTargets = ram[0xDE] = Level = 0; BonusStage = 4;
  }
  Prize = Prize + 1 < 10 ? Prize + 1 : 1;
  MoveMeter(); PrizeNumbers();
  StartScreen(0x28);
}
static void PrizePicture(void) {                               /* 1:DF5B */
  u8 hi = ram[0x436];
  if (FrameCount & 2) {
    PpuAt((u16)((0x22 | hi) << 8 | 0xCE)); for (int i = 0; i < 16; i++) { PpuPut(PrizeTiles[i]); hw_spend(4); }
    PpuAt((u16)((0x22 | hi) << 8 | 0xEE)); for (int i = 16; i < 32; i++) { PpuPut(PrizeTiles[i]); hw_spend(4); }
    Delay(0x23, 1); hw_spend(10);
  } else {
    u8 d = FrameCount & 1 ? 13 : 0; int x = 0x20 | d;
    for (int row = 0x23; row <= 0x63; row += 0x20, x += 14 + 12) { PpuAt((u16)((0x23 | hi) << 8 | (row + d))); hw_spend(24); for (int i = 0; i < 13; i++) { PpuPut(PrizeTiles[x + i]); hw_spend(6); } }
  }
  SendColours();
  hw_write(PPUCTRL, 0x0C);
  PpuAt((u16)(ram[0x434] << 8 | ram[0x432])); hw_read(PPUDATA); u8 a = hw_read(PPUDATA), b = hw_read(PPUDATA);
  PpuAt((u16)((ram[0x434] & 0xFB) << 8 | ram[0x432])); PpuPut(a); PpuPut(b);
  hw_write(PPUADDR, 0x20); ShowPictureAt(0x20); SetBgBanks(0); Delay(0x5A, 6); SetBgBanks(0x40);
  SoundFrame();
}
static void PrizeStars(void) { OamNext = 0x24; Stars(); HideSprites(OamNext); }                                      /* 1:DEA5 */
static bool AllDarker(void) {                                  /* 0:A506. True: nothing is left */
  u8 n = 0;
  for (int i = 31; i >= 0; i--) if (Colours[i] != 0x0F) { n++; Colours[i] = Colours[i] >= 0x10 ? Colours[i] - 0x10 : 0x0F; }
  return (u8)(n - 1) & 0x80;
}
static void PrizeRuns(void) {                                  /* 1:DE29 */
  PrizePicture();
  u8 c = (A(0xA6D0 + Player) & 15) | rom8(1, 0xDEAD + (FrameCount >> 1 & 7));
  for (int i = 2; i >= 0; i--) { ram[0x39C + i] = c; c = c >= 0x10 ? c - 0x10 : 0x0F; }
  if (!ram[0x436]) {
    ClearFrameScore();
    u8 n = (Prize == 1 ? 10 : Prize) - 1;                      /* larger prizes run faster */
    do {
      int x = 3;
      while (x >= 0 && --PrizeDigits[x] & 0x80) PrizeDigits[x--] = 9;
      if (x < 0) { ClearPrize(); if (!(--ram[0x437] & 0x80)) GameState = 0x2C; break; }
      ScoreAdd[2] += 10;
    } while (--n);
    BankFrameScore(); PrizeNumbers();
  }
  MoveMeter();
  for (int i = 31; i >= 0; i--) { int v = rom8(1, 0xDEC9 + i) + ram[0x42D + (i & 3)]; OamPage[4 + i] = v > 255 ? 0 : (u8)v; }
  PrizeStars();
}

/* ---- fireworks after an extra prize ------------------------------------------------------------------------------------------------------------------------- */
#define Show     ram[0x678]                             /* $FF: it begins, 1: soon over, 2: over when the last colour has gone */
#define RX       (&ram[0x669])
#define RY       (&ram[0x66C])
#define RWay     (&ram[0x66F])
#define RColour  (&ram[0x675])
#define RFlies   (&ram[0x15E])
#define ColourUse (&ram[0x1AB])
#define Bit      (&ram[0x140])                          /* 30 sparks: tile step in bits 2-5, bit 6 left, bit 7 up */
static u8 S(int a) { return romp(6, (u16)a); }
static void Launch(int r) {                                    /* 6:A684 */
  u8 c = NextRandom() & 15;
  for (;; c++) { if (c >= 12) c -= 7; if (!ColourUse[c]) break; }
  RColour[r] = c;
  u8 shade = Show ? c + 1 : 0; int at = S(0xAA81 + r);
  ram[0x390 + at] = shade; ram[0x391 + at] = shade | 0x10; ram[0x392 + at] = shade | 0x30;
  if (!ram[0x49D]) SoundCh3 = 0x50;
  RX[r] = Show ? (NextRandom() & 0x7F) + 0x40 : S(0xAA7B + r); RY[r] = 0xE0;
  ram[0x19D + r] = 3; ram[0x672 + r] = Show ? Random[2] | 0x20 : 0x90;
  u8 w = RX[r] & 0xB8; RWay[r] = !Show ? S(0xAA7E + r) : w & 0x80 ? w : w ^ 0x38;
  if (GameState != 0x2A) RX[r] += 0x40;
  RFlies[r]++;
}
static void Burst(int r) {                                     /* 6:A9BB */
  int k = ram[0x1AA] + 1 >= 3 ? 0 : ram[0x1AA] + 1;
  u8 at = S(0xA9B5 + k), size = S(0xA9AC + k), n = S(0xA9AF + k), step = S(0xA9B2 + k), look = S(0xAA74 + k), i = 0;
  ram[0x1AA] = (u8)k; SoundCh3 = S(0xA9B8 + k);
  ram[0x1A4 + k] = RX[r]; ram[0x1A7 + k] = RY[r];
  ColourUse[RColour[r]] = look;
  if (!Show) Show = 2;
  int shift = GameState == 0x2A ? (!size ? 0 : size & 0x80 ? 1 : -1) : !size ? 1 : size & 0x80 ? 2 : 0;
  do {
    ram[0x7C5 + at] = RX[r]; ram[0x645 + at] = RY[r];
    u8 dx = E(0x8000 + i), dy = E(0x8040 + i);
    ram[0x161 + at] = shift < 0 ? dx << 1 : dx >> shift; ram[0x17F + at] = shift < 0 ? dy << 1 : dy >> shift;
    Bit[at] = (u8)r | look;
    at--; i += step;
  } while (--n);
}
static void FlyRocket(int r) {                                 /* 6:A8F3 */
  if (!(FrameCount & 3)) {
    int k = ram[0x1A3] = ram[0x1A3] - 1 == 0x0E ? 0x1D : ram[0x1A3] - 1;
    if (!(Bit[k] & 0x20)) {
      ram[0x7C5 + k] = RX[r]; ram[0x645 + k] = RY[r];
      ram[0x17F + k] = (u8)((ram[0x19D + r] << 8 | ram[0x672 + r]) >> 2); ram[0x161 + k] = RWay[r] & 0x7F;
      Bit[k] = (u8)r | 0x18 | (RWay[r] & 0x80 ? 0 : 0x40);
    }
  }
  int v = (ram[0x19D + r] << 8 | ram[0x672 + r]) - 10; if (v < 0) v = 0;
  ram[0x19D + r] = (u8)(v >> 8);
  if (v < 0x40) { RFlies[r] = 0; Burst(r); return; }
  ram[0x672 + r] = (u8)v;
  u8 m = RWay[r] & 0x7F;
  if (m) m = m + 3 < 0x80 ? m + 3 : 0x7F;
  RWay[r] = m | (RWay[r] & 0x80);
  Add2(&RX[r], &ram[0x663 + r], RWay[r] & 0x80 ? -m : m);
  Add2(&RY[r], &ram[0x666 + r], -v);
  ram[0x1A0 + r] = S(0xAA77 + (RY[r] >> 6));
}
static void Mirrored(int k) {                                  /* 6:A835. Half of them are drawn four times, around the middle of the burst */
  u8 *s = Sprite(OamNext), step = Bit[k] >> 2 & 15; int b = S(0xA8D4 + k);
  if (GameState == 0x2A) s[1] = S(0xA81F + step); else if (Show == 2) s[1] = S(0xA80F + step);
  u8 mx = ram[0x1A4 + b], my = ram[0x1A7 + b], x = ram[0x7C5 + k], y = ram[0x645 + k], x2 = 2 * mx - x, y2 = 2 * my - y;
  u8 at = OamNext;
#define O(n) OamPage[(u8)(at + (n))]
  O(11) = x; O(7) = O(15) = x2; O(4) = y; O(8) = O(12) = y2 < my ? y2 : 0xF8;
  if (x2 >= mx) O(4) = O(12) = 0xF8;
  if (O(3) < mx) O(0) = O(8) = 0xF8;
  O(6) = O(10) = O(14) = O(2); O(5) = O(9) = O(13) = O(1);
  OamNext = at + 16;
}
static void Fireworks(void) {                                  /* 6:A648 */
  for (int r = 2; r >= 0; r--) {
    CurBall = (u8)r;
    if (!RFlies[r]) {
      if (Show && !(Show & 0x80)) continue;
      if (Show) {
        u8 c = RColour[r];
        if (!(c & 0x80) && ColourUse[c]) { if (ColourUse[c] == 0x32) { u8 *p = &ram[0x392 + S(0xAA81 + r)]; *p = (*p & 15) | 0x20; } continue; }
        if ((FrameCount >> 3 & 3) != r) continue;
      }
      Launch(r);
    }
    ColourUse[RColour[r]] = 0x50;
    FlyRocket(r);
    u8 *s = Sprite(OamNext); s[3] = RX[r]; s[0] = RY[r]; s[1] = ram[0x1A0 + r]; s[2] = (u8)r; OamNext += 4;
  }
  u8 fade = FrameCount & 7 ? 0 : 4;
  for (int k = 0; k < 30; k++) {
    if (!Bit[k]) continue;
    Bit[k] -= fade;
    if (!(Bit[k] & 0x3C)) { Bit[k] = 0; continue; }
    if (!OamNext) continue;
    u8 *s = Sprite(OamNext); s[1] = S(0xA7FF + (Bit[k] >> 2 & 15)); s[2] = Bit[k] & 3;
    Add2(&ram[0x7C5 + k], &ram[0x6B9 + k], Bit[k] & 0x40 ? -ram[0x161 + k] : ram[0x161 + k]); s[3] = ram[0x7C5 + k];
    Add2(&ram[0x645 + k], &ram[0x6D7 + k], Bit[k] & 0x80 ? -ram[0x17F + k] : ram[0x17F + k]); s[0] = ram[0x645 + k];
    if (k < 15) Mirrored(k); else OamNext += 4;
  }
}
static void DrawFireworks(void) { OamNext = 4; Fireworks(); HideSprites(OamNext); }                                  /* 0:A577 */
static void ShowColours(void) {                                /* 0:A496 */
  for (int i = 0; i < 16; i++) ram[0x39F + i] = A(0xA4AC + (Kind ? 16 : 0) + i);
}
static void OpenFireworks(void) {                              /* 0:A449 */
  ShowColours();
  for (int i = 0; i < 30; i++) Bit[i] = 0;
  for (int r = 0; r < 3; r++) { RColour[r] = 0xFF; RFlies[r] = 0; }
  for (int i = 0; i < 12; i++) ColourUse[i] = 0;
  ram[0x1A3] = 0x1D; Show = 0xFF;
  PlayMusic(13);
  GameState = 0x50;
}
static void PictureWithSplit(void) {                           /* 0:BDC2: from line $0697 on, other tiles */
  ram[0x18] = 0x5E; ram[0x19] = 0x90;
  hw_write(MMC3_IRQLATCH, ram[0x697]); hw_write(MMC3_IRQRELOAD, 1); hw_write(MMC3_IRQON, 1); hw_irq_on();
  PlayPicture(); SetBgBanks(0x18);
  hw_write(MMC3_SELECT, 0xC4); hw_write(MMC3_DATA, 0x46); hw_write(MMC3_SELECT, 0xC5); hw_write(MMC3_DATA, 0x47);
}
static void SpriteColoursAndPicture(void) { PpuAt(0x3F10); for (int i = 16; i < 32; i++) PpuPut(Colours[i]); PictureWithSplit(); }             /* 0:A521 */
static void SendTextHalf(void) { PpuAt((u16)(0x2B00 | ram[0x4B])); for (int i = 0; i < 7; i++) PpuPut(TextTiles[ram[0x4A] + i]); }             /* E:9A67 */
static void FireworksOver(void) {                              /* 0:A4CC: state $54 */
  SpriteColoursAndPicture(); SoundFrame();
  if (--StateTimer & 0x80) { GameState = 0x48; return; }
  if (StateTimer) { DrawFireworks(); return; }
  ShowColours(); NoShots();
}
static void FireworksFade(void) {                              /* 0:A4EB: state $50 */
  SpriteColoursAndPicture(); SoundFrame();
  if (!(FrameCount & 3) && AllDarker()) { HideAll(); GameState = 0x52; }
}
static void FireworksRun(void) {                               /* 0:A532: state $52 */
  SendTextHalf(); SpriteColoursAndPicture(); SetSpriteBanks(0x40);
  SoundFrame(); ReadPads(); StageText();
  u8 lit = 0;
  for (int i = 11; i >= 0; i--) if (ColourUse[i]) { ColourUse[i]--; lit++; }
  if (Show & 0x80) { if (!MusicPlays()) Show = 1; }
  else if (!lit && Show == 2) { StateTimer = 0x50; GameState = 0x54; return; }
  else if (!lit && Show == 1) Show--;
  DrawFireworks();
}

/* ---- one frame --------------------------------------------------------------------------------------------------------------------------------------------------- */
static void AfterPicture(void) {                               /* 1:D1F2 */
  MusicWanted = 0xFF;
  if (GameState == 0x48) {
    ClearFrameScore();
    if (StageFrame()) return;
    if (Act == 5) { ram[0x69E]--; SoundCh3 = 0x3A; }
    else if (Act == 4 && !ram[0x6A2] && !(FrameCount & 1)) for (u8 n = ScoreAdd[2]; n; n--) CountSound();
    BankFrameScore(); StageText();
  } else Doors();
  ReadPads(); ChangeMusic(); SoundFrame();
  if (!GameState) { PpuCtrl = 0x88; hw_write(PPUMASK, 8); SetSpriteBanks(0x40); }
  if (GameState == 0x48 && !ram[0xFC] && Act == 5) {
    ram[0xFC]++;
    BonusTargets = (BonusTargets + 0x10) | 0x80; if (BonusTargets == 0xC0) BonusTargets = 0xD0;
    OpenFireworks();
  }
}
static void SpriteStagePicture(void) { PpuCtrl = 0xA8; hw_write(PPUCTRL, 0xA8); SetSpriteBanks(0x3C); }             /* 1:D1E6: sprites of 8 x 16 for the doors */
static void UpperTiles(void) { if (ram[0x697] == 6) { hw_write(MMC3_SELECT, 0xC4); hw_write(MMC3_DATA, 0x16); hw_write(MMC3_SELECT, 0xC5); hw_write(MMC3_DATA, 0x17); } }
static void PlayStage(void) {                                  /* 1:D128: state $48 */
  SendTextHalf(); SendText();
  if (Kind & 0x80) {
    for (int i = 7; i >= 0; i--) {                             /* the panels that glow: colours of 2 x 2 tiles */
      u16 at = (u16)(0x2B00 | ram[0x419 + i]);
      PpuAt(at); hw_read(PPUDATA); u8 v = (hw_read(PPUDATA) & ram[0x421 + i]) | ram[0x429 + i];
      PpuAt(at); PpuPut(v);
    }
    for (int i = 5; i >= 0; i--) { PpuAt((u16)(ram[0x437 + i] << 8 | ram[0x431 + i])); PpuPut(ram[0x43D + i]); }
  }
  PpuCtrl &= 0x8A;
  if (ScrollY == 0x70) { ScrollY = 0x80; PpuCtrl = 0x8A; }
  PictureWithSplit(); UpperTiles();
  hw_write(MMC3_SELECT, 0xC0); hw_write(MMC3_DATA, 0x40);
  hw_write(MMC3_SELECT, 0xC1); hw_write(MMC3_DATA, Act & 0x80 || !Act ? 0x42 : 0x16);
}
void StageNmi(u8 state) {
  switch (state) {
    case 0x28: PrizePicture(); Fade(true, 0x2A, 5); PrizeStars(); return;
    case 0x2A: PrizeRuns(); return;
    case 0x2C: PrizePicture(); if (!(FrameCount & 3) && AllDarker()) BackToTable(); else PrizeStars(); return;
    case 0x42: LoadStage(); return;
    case 0x4A: BackToTable(); return;
    case 0x50: FireworksFade(); return;
    case 0x52: FireworksRun(); return;
    case 0x54: FireworksOver(); return;
    case 0x40: if (Wall == 0x78) { ScrollX = 0; StartSplits(); } else { SendColumn(); ScrollX = 0; StartSplits(); SpriteStagePicture(); } break;
    case 0x44: SendColumn(); PictureWithSplit(); UpperTiles(); SpriteStagePicture(); break;
    case 0x4C: SendColumn(); StartSplits(); SpriteStagePicture(); break;
    case 0x48: PlayStage(); break;
  }
  AfterPicture();
}

/* 8:ADC5. A flash of lightning at the lane: called at the end of each frame of play while $FB runs */
void Lightning(void) {
  if (!ram[0xFB]) return;
  if (!(FrameCount & 3)) SoundCh3 = 0x26;
  u8 n = ram[0xFB]--; if (n >= 16) n = G(0xAF0A + (n >> 4));
  if (!OamNext) return;
  u8 x = 0xB9 - NudgeX, y = 0x8F, way = 0, left = 1;
  u8 hi = (NextRandom() & 0x3F) | 0x80; u16 p = (u16)(hi << 8 | NextRandom());                /* any bytes of the program serve as chance */
  for (;;) {
    int k = G(0xAED2 + ((G(p) & 7) | way)); u8 *s = Sprite(OamNext);
    s[0] = y - G(0xAEBA + k); y = s[0] - G(0xAEAE + k); s[1] = G(0xAE8A + k) + (n ? 0 : 3); s[2] = G(0xAE96 + k);
    s[3] = x - G(0xAEC6 + k); x = s[3] - G(0xAEA2 + k);
    if (!(OamNext += 4)) return;
    p++;
    if (n-- == 0) return;
    if (!--left) { way = G(0xAEF2 + (way >> 1 | (G((u16)(p + k)) & 3))); left = (Random[1] & 2) + 1; }
  }
}
