/* Everything around the table: title, menu, high scores, the bonus count between two balls, names, the end of the game, pause.
 * $16 counts through the pictures of the opening: 0, 2 the title with the best scores, 4, 8 the maker's sign with a spoken line,
 * 6 the text pages, 7 the menu. */
#include "game.h"

#define Page     ram[0x16]
#define MenuY    ram[0x14]
#define MenuDir  ram[0x15]
#define Blend    ram[0x32]
#define BendLo   ram[0x36]                              /* how far the title is still pulled apart */
#define BendHi   ram[0x37]
#define Counted  ram[0x62]                              /* how often the speed has been counted; bit 7: now it goes into the score */
#define ToGoLo   ram[0x63]                              /* the bonus that is left: below 100, and hundreds */
#define ToGoHi   ram[0x64]
#define Letters  (&ram[0x5D])
#define LetterAt ram[0x60]
#define Rank     ram[0x65]
#define Entries  (&ram[0x300])                          /* ten best scores, 13 bytes: 3 letters, player, 8 digits, - */
#define NewEntry (&ram[0x382])
#define TextX    ram[0x2C]
#define TextY    ram[0x2D]
#define LastDigit ram[0x36]
enum { ENTRY = 13, PAD_A = 0x80, PAD_START = 0x10 };

static u8 A(int a) { return rom8(0, a); }
static u8 E(int a) { return rom8(14, a); }
static u8 F(int a) { return rom8(15, a); }
static u8 Bcd(u8 n) { return E(0x9965 + n); }
static u8 Tick4(void) { return FrameCount >> 2 & 3; }
static void Mirror(u8 how) { hw_write(MMC3_MIRROR, how); }

/* ---- text: 8:A8F8. Letters of 2 x 2 tiles ---------------------------------------------------------------------------------- */
static u8 LetterNumber(u8 c) {                                 /* 8:AA23 */
  switch (c) {
    case '*': return Player + 1; case '%': return BallNumber + 1;
    case ',': return 0x24; case '.': return 0x25; case '(': return 0x27; case ')': return 0x28; case ' ': return 0x29; case '-': return 0x2A;
    case 'a': case 'b': case 'c': case 'd': return c - 'a' + 0x2B;
    case '=': return 0x2F; case '\'': return 0x30; case 'x': case 'y': case 'z': return c - 'x' + 0x31;
  }
  return c >= 'A' ? c - 'A' + 10 : c - '0';
}
static u8 Glyph(u8 n, int part) { return rom8(8, 0xAC8F + (u8)((n << 2) + part)); }
static void PutLetter(u8 c) {
  u8 n = LetterNumber(c); u16 at = (u16)(TextY << 8 | TextX);
  PpuAt(at); PpuPut(Glyph(n, 0)); PpuPut(Glyph(n, 1));
  PpuAt(at + 32); PpuPut(Glyph(n, 2)); PpuPut(Glyph(n, 3));
}
static void PrintLetter(u8 c) { ram[0x3A] = c; ram[0x30] = ram[0x31] = 0xFF; PutLetter(c); TextX += c == '\'' || c == ',' ? 1 : 2; }     /* 8:A8ED */
static void PrintAt(u8 x, u8 y, u8 c) { TextX = x; TextY = y; PrintLetter(c); }
/* Numbers $32-$45 are the high scores in memory (8 digits, commas are put in), $84-$97 the names that go before them. */
u8 PrintText(u8 n) {
  u16 p = (u16)(rom8(8, 0xAA9F + n) | rom8(8, 0xAAA0 + n) << 8); u8 y = 0;
  ram[0x30] = n; ram[0x31] = 0;
  if (p < 0x8000) { TextY = 0x23; TextX = 0x0C; } else { TextX = mem(8, p); TextY = mem(8, p + 1); y = 2; }
  for (;;) {
    u8 c = mem(8, p + y);
    if (!c) {
      n = ram[0x30];
      if (n < 4 || n >= 0x18) { ram[0x30] = n & 0x7F; return ram[0x30]; }
      TextX = rom8(8, 0xA9CE + n); TextY = rom8(8, 0xA9CF + n);
      p = 0x300 + rom8(8, 0xA9E4 + (n >> 1)); ram[0x30] = n | 0x80; y = 0;
      continue;
    }
    if (c == 1) TextX++; else { PutLetter(c); ram[0x3A] = c; TextX += c == '\'' || c == ',' ? 1 : 2; }
    y++;
    n = ram[0x30];
    bool score = n >= 0x32 && n < 0x46, name = n >= 0x84 && n < 0x98;
    if ((score && y == 2) || (name && y == 6)) { if (ram[0x3A] != ' ') PutLetter(','); TextX++; }
    else if ((score && y == 5) || (name && y == 9)) { PutLetter(','); TextX++; }
    else if (name && y == 3) { TextX += 4; y++; }
  }
}
void PrintTexts(u8 n, u8 count) { do n = PrintText(n) - 2; while (--count); }                                     /* 0:B34B: from n downwards */

/* ---- 7:D5AD. 48 stars fly out of the middle; the odd frames show them mirrored, so there seem to be 96 ------------------------ */
#define Star      (&ram[0x730])                         /* its tile, 0 = none */
#define StarSpeed (&ram[0x531])
#define StarAngle (&ram[0x760])
#define StarPush  (&ram[0x790])
static bool MoveStar(int at, u8 step) {                        /* at: +0 x, +$90 y */
  int d = (rom8(7, 0xD717 + step) << 8 | rom8(7, 0xD817 + step)) >> 3;
  int v = (ram[0x640 + at] << 8 | ram[0x610 + at]) + (ram[0x670 + at] ? -d : d);
  ram[0x610 + at] = (u8)v;
  if (v < 0 || v > 0xFFFF) return false;
  ram[0x640 + at] = (u8)(v >> 8);
  return true;
}
void GrowStars(u8 clock) {                                     /* 7:D6DE */
  if (clock & 3) return;
  for (int i = 47; i >= 0; i--) {
    if (!Star[i]) continue;
    int s = StarPush[i] + ram[0x5A];
    s = (s >> 2) + StarSpeed[i] + (s >> 1 & 1);
    StarSpeed[i] = s > 255 ? 255 : (u8)s;
    Star[i] = StarSpeed[i] < 0x80 ? 0xD8 : StarSpeed[i] < 0xC0 ? 0xD9 : 0xDA;
    if (StarSpeed[i] >= 0xC0 && StarSpeed[i] != 0xFF) StarSpeed[i]++;
  }
}
void DrawStars(void) {                                         /* 7:D67E */
  u8 at = OamNext, flip = FrameCount & 1 ? 0xFF : 0;
  for (int i = 47; i >= 0; i--) {
    if (!Star[i]) continue;
    OamPage[at + 1] = Star[i]; OamPage[at + 3] = ram[0x640 + i] ^ flip; OamPage[at] = ram[0x6D0 + i] ^ flip; OamPage[at + 2] = 0x20;
    if (!(at += 4)) break;
  }
  OamNext = at;
}
static void NewStar(int i) {                                   /* 7:D638 */
  ram[0x610 + i] = ram[0x6A0 + i] = StarSpeed[i] = 0; ram[0x640 + i] = ram[0x6D0 + i] = 0x80;
  StarAngle[i] = NextRandom() & 15; StarPush[i] = (NextRandom() & 7) + 1;
  u8 q = NextRandom() & 3; ram[0x670 + i] = rom8(7, 0xD676 + q); ram[0x700 + i] = rom8(7, 0xD67A + q);
  Star[i] = 0xD8;
}
void Stars(void) {
  u8 turn = FrameCount >> 1 & 0x3F;
  GrowStars(FrameCount);
  for (int i = 47; i >= 0; i--) {
    if (Star[i]) {
      u8 step = (StarSpeed[i] & 0xF0) | StarAngle[i];
      if (MoveStar(i, step) && MoveStar(i + 0x90, step ^ 15)) continue;
      Star[i] = 0;
    }
    if (i == turn) NewStar(i);
  }
  if (OamNext) DrawStars();
}
static void OnlyStars(void) { OamNext = 4; Stars(); HideSprites(OamNext); }                                          /* F:E654 */

/* ---- shared --------------------------------------------------------------------------------------------------------------------- */
static void NextScreen(void);
static void NextPage(void) { Page = Page + 1 < 8 ? Page + 1 : 0; NextScreen(); }                                     /* F:E239 */
static void FadeHere(bool in, u8 colours) { Fade(in, GameState + 2, colours); }
/* 0:B22A. Time over, or a button? In states $16 and $1E the time runs half as fast. */
static bool GoOn(void) {
  if (!((GameState == 0x1E || GameState == 0x16) && !(FrameCount & 1)) && !--StateTimer) return true;
  return PadPressed;
}
static void ClearTable(void) { StopClearDark(); Mirror(0); LoadTiles(0x40, 4); }                                     /* 0:A86D */
void SplitTiles(u8 delay, u8 banks) { SendColours(); ShowPicture(); SetBgBanks(0); Delay(delay, 7); SetBgBanksNow(banks); }

/* ---- text pages (6) -------------------------------------------------------------------------------------------------------------- */
static void OpenTextPage(void) {                               /* F:EED0 */
  StopClearDark(); Mirror(1);
  PutPictures(9, 10); PutPicture(0x14); PutPicture(0x19); PutPicture(0x1E);
  SetBgBanks(0x44); LoadGlyphs(5, GLYPH_LOW);
  ScrollY = 0x10; StateTimer = Page == 7 ? 0x14 : 0x0A;
  StartScreen(0x34);
}
static void TextPageFrame(void) { SplitTiles(0x6A, 0x44); ReadPads(); SoundFrame(); }                                /* F:EF4E */
static void TextPageFades(void) { TextPageFrame(); FadeHere(GameState == 0x34, 4); if (!FadeStep && GameState == 0x3A) NextPage(); }   /* F:EF0D */
static void TextPageWaits(void) {                              /* F:EF2B */
  TextPageFrame();
  if ((StateTimer >= 10 || !PadPressed) && (FrameCount & 0x1F || --StateTimer)) return;
  Page++; GameState += 2; NextScreen();
}

/* ---- the sign (4, 8), with speech ------------------------------------------------------------------------------------------------- */
static void OpenSign(void) {                                   /* 0:B1D0 */
  StopClearDark(); Mirror(1);
  ScrollX = 0xF0; ScrollY = 0x0C; StateTimer = 0;
  PutPictures(0, 2);
  StateTimer = 0xFF; Say(NextRandom() & 2);
  StartScreen(0x06);
}
void SignPicture(void) {                                       /* E:8FCF */
  SendColours(); ram[0x18] = 0xF0; ram[0x19] = 0x8F;
  hw_write(MMC3_IRQLATCH, 0x73); hw_write(MMC3_IRQRELOAD, 1); hw_write(MMC3_IRQON, 1); hw_irq_on();
  ShowPicture(); SetBgBanks(0);
}
static void SignFrame(void) {                                  /* 0:B1FD */
  SignPicture(); SoundFrame();
  if (GameState == 8) {
    ReadPads();
    if (!(SpeechWanted & 0x80)) { if (!SpeechDelay) { PlaySpeech(2); return; } SpeechDelay--; }
    if (GoOn()) GameState += 2;
    return;
  }
  FadeHere(GameState < 7, 2);
  if (FadeStep) return;
  if (Page == 8) Page = 6;
  NextPage();
}

/* ---- the title (0, 2) and the menu (7) --------------------------------------------------------------------------------------------- */
/* 0:B013. Which of the best scores belong to the last game? Their numbers shine. */
static void BlinkRanks(void) {
  u8 shade = Tick4() + 1, from = Page ? 0x78 : 0x37;
  for (int i = 9; i >= 0; i--) {
    u8 c = Entries[from] & A(0xB07B + i) ? shade : 0, *to = &ram[0x110 + A(0xB071 + i)];
    to[0] = A(0xB08F + c); to[1] = A(0xB094 + c); to[2] = A(0xB099 + c); to[15] = A(0xB09E + c); to[16] = A(0xB0A3 + c); to[17] = 0;
    from -= A(0xB085 + i);
  }
}
static void SendRanks(void) {                                  /* E:8633 */
  hw_write(PPUCTRL, 0x0C);
  for (int k = 0, i = 0; k < 4; k++) { PpuAt((u16)(0x290A + k)); for (int n = 0; n < 15; n++) PpuPut(ram[0x110 + i++]); hw_spend(56); }
}
/* F:E193. 128 lines: scroll at $0780, screen at $0700, the movement at $0600/$0680 */
static void StartWave(u8 back) {
  for (int x = 0; x < 128; x += 2) {
    ram[0x600 + x] = 1; ram[0x601 + x] = back; ram[0x701 + x] = 0x89; ram[0x700 + x] = 0x88;
    ram[0x680 + x] = ram[0x681 + x] = (u8)(x << 2 & 0xE0) | 0x1E;
  }
  BendLo = BendHi = 0xFF; Blend = 0; StateTimer = 0;
}
static void OpenTitle(void) {                                  /* F:E167 */
  ClearTable();
  BlinkRanks();
  if (Page) { PrintTexts(0x16, 5); PrintTexts(2, 2); } else PrintTexts(0x0C, 7);
  PutPicture(0x16);
  StartWave(0xFF);
  StartScreen(0x0E);
}
static void MenuWave(void) {                                   /* F:E3A1 */
  for (int i = 0; i < 128; i++) ram[0x700 + i] = i & 1 ? 0x88 : 0x89;
  for (int i = 1; i >= 0; i--) { u8 *c = &ram[0x39C + i]; if (*c != 0x0F) *c = (*c & 0x30) | 8; }
  if (GameState != 0x16) return;
  u8 dir = MenuDir;
  if (PadHeld & 8) dir = 0xFF;
  if (PadHeld & 4) dir = 1;
  u8 y = dir + MenuY;
  if (y < 0x18) { y = 0x18; dir = 0; }
  if (y >= 0x61) { y = 0x60; dir = 0; }
  if (y == 0x30 || y == 0x48) dir = 0;                         /* it slides on until it is on a line */
  MenuDir = dir; MenuY = y;
  for (int i = 0; i < 0x18; i++) ram[0x700 + (u8)(y + i)] = 0x88;
  if (!(FrameCount & 3)) {
    u8 last = ram[0x697 + y];
    for (int i = 0x16; i >= 0; i--) ram[0x681 + y + i] = ram[0x680 + y + i];
    ram[0x680 + y] = last;
  }
  if (PadHeld) {
    StateTimer = 0;
    if (PadHeld & PAD_START) for (int n = 3; n >= 0; n--) if (y == F(0xE444 + n)) { LastPlayer = (u8)n; GameState = 0x1A; break; }
  } else if (GoOn()) GameState = 0x18;
}
static void Wave(void) {                                       /* F:E328 */
  int back = -(BendHi << 8 | BendLo) >> 8 & 0xFF;
  ram[0x34] = -BendLo; ram[0x35] = (u8)back;
  if (back != 0xFF) { for (int x = 0; x < 128; x += 2) { ram[0x780 + x] = ram[0x600 + x] + back; ram[0x781 + x] = ram[0x601 + x] - back; } return; }
  if (GameState >= 0x14) { MenuWave(); return; }
  u8 last = ram[0x6FF];
  for (int i = 126; i >= 0; i--) ram[0x681 + i] = ram[0x680 + i];
  ram[0x680] = last;
  if (!Blend) {                                                /* the two pictures lie on each other: straight until a button */
    if (GoOn()) Blend++;
    for (int x = 0; x < 128; x += 2) { ram[0x780 + x] = 1; ram[0x701 + x] = 0x88; }
    return;
  }
  for (int i = 63; i >= 0; i--) ram[0x701 + i] = ram[0x700 + i];                               /* the other picture comes from both sides */
  for (int i = 0; i < 64; i++) ram[0x740 + i] = ram[0x741 + i];
  ram[0x700] = ram[0x77F] = 0x89;
  if (ram[0x740] == 0x89) GameState = 0x12;
}
static void OpenMenu(void) {                                   /* 0:A839 */
  ClearTable();
  PrintTexts(0x1E, 4); PrintText(0x20); PutPicture(2); PutTwoPictures();
  StartWave(1); Wave();
  BendHi = 0; BendLo = 0x0F; MenuWave();
  SetSplitHandler(2);
  StartScreen(0x14);
}
static void NewGame(void);
static void AfterFade(void) { if (!GameState) NewGame(); else if (GameState & 0x80) NextPage(); else Wave(); }
static void TitleFades(void) {                                 /* F:E1DB: states $0E, $12 */
  SendColours(); SendRanks(); ShowPicture();
  Delay(0xE6, 6); hw_write(PPUCTRL, 0x89); Delay(0x64, 12); hw_write(PPUCTRL, 0x88);
  SoundFrame(); BlinkRanks();
  bool in = GameState == 0x0E;
  Fade(in, in ? 0x10 : 0xFF, 3);
  AfterFade();
}
static void MenuPicture(void) {                                /* F:E273 */
  SendColours();
  hw_write(MMC3_IRQLATCH, 0x4E); hw_write(MMC3_IRQRELOAD, 1); hw_write(MMC3_IRQON, 1); hw_irq_on();
  ShowPicture(); SetBgBanks(0); Delay(0x66, 7); SetBgBanksNow(0x40);
  for (u8 was = ram[0x45]; ram[0x45] == was; ) hw_spend(WAITING);   /* until line $4E */
  hw_spend(45);
  WavySplits(0x17);
  SoundFrame(); ReadPads();
}
static void MenuFades(void) {                                  /* F:E249: states $14, $18, $1A */
  MenuPicture();
  if (GameState == 0x14) Fade(true, 0x16, 1); else Fade(false, GameState == 0x1A ? 0 : 0xFF, 1);
  AfterFade();
}
static void WaveOn(void) {                                     /* F:E2E1 */
  int v = BendHi << 8 | BendLo; v -= v >> 4;
  BendLo = (u8)v; BendHi = (u8)(v >> 8);
  Wave();
  if (PadPressed && GameState == 0x10) GameState = 0x12;
}
static void MenuWaits(void) { MenuPicture(); WaveOn(); }                                                             /* F:E2BA */
static void TitleWaits(void) {                                 /* F:E2C0 */
  SendRanks(); ShowPicture();
  if (ram[0x35] != 0xFF) { hw_spend(45); Delay(0xC0, 6); WavySplits(0); }
  BlinkRanks(); SoundFrame(); ReadPads();
  WaveOn();
}
static void NextScreen(void) {                                 /* E:894B */
  StopScreen(); ClearTiles();
  switch (Page) { case 0: case 2: OpenTitle(); break; case 4: case 8: OpenSign(); break; case 6: OpenTextPage(); break; default: OpenMenu(); }
}

/* ---- a new game, the next ball ------------------------------------------------------------------------------------------------------- */
void ReadyTiles(void) {                                 /* 1:D891 */
  ram[0x5A] = 0x10; LoadTiles(0x44, 5); SetSpriteBanks(0x44);
  for (int i = 0; i < 48; i++) Star[i] = 0;
}
static void ClearForStars(void) { StopAndClear(); Mirror(0); LoadTiles(0x40, 4); ReadyTiles(); }                     /* 1:D88B */
static void ReadyPicture(void) { PutTwoPictures(); PutPicture(5); PrintTexts(0x24, 2); ReadyTiles(); PlayerSpriteColours(); SetBgBanks(0x44); }  /* E:92F8 */
static void OpenReady(void) { StateTimer = 0xB4; PlayMusic(7); StartScreen(0x1C); }                                  /* E:92EA */
static void NewGame(void) {                                    /* E:92BC */
  StopClearDark(); ClearGameMemory();
  SoundOn = SoundOnSaved;
  for (int i = 15; i >= 0; i--) for (int p = 0; p < 4; p++) ram[0x100 + 16 * p + i] = F(0xECF6 + i);           /* what each player keeps from ball to ball */
  for (int p = 0; p < 4; p++) ram[0x20 + p] = F(0xECF6);
  StopAndClear(); AllDark();
  ReadyPicture(); OpenReady();
}
static void SaveForPlayer(void) {                              /* F:ECB2 */
  if (!InBonusStage && Phase == 4) Phase = 3;
  if (ExtraBallLights == 5) ExtraBallLights = 0;
  if (ram[0x20 + Player] != 0xFF) ram[0x20 + Player] = BonusTargets;
  for (int i = 0; i < 16; i++) ram[0x100 + (u8)(F(0xECF2 + Player) + i)] = ram[F(0xED06 + i)];
}
static void LoadForPlayer(void) { for (int i = 0; i < 16; i++) ram[F(0xED06 + i)] = ram[0x100 + (u8)(F(0xECF2 + Player) + i)]; }   /* F:EC96 */
/* 0:A226. The table as it is before a ball, or after a bonus stage */
void SetUpTable(void) {
  CopyMaskCode();
  SetBgBanks(0x40); PutPictures(0x1B, 2);
  CameraY[0] = ScrollY = 0x6C;
  for (int i = 0; i < 42; i++) TextTiles[i] = 0;
  PickTextHalf();
  for (int i = 0; i < 22; i++) ram[0x6D9 + i] = F(0xEF76 + i);
  NudgeX = EndOfBall = NudgesLeft = NudgesRight = FlipUpper = BallsLocked = KickbackUsed = 0;
  for (int i = 0; i < 2; i++) FlipLeftRight[i] = FlipperIced[i] = LockDelay[i] = FlipperHurt[i] = 0;
  ram[0xF9] = ram[0xFB] = 0;
  for (int i = 0; i < 18; i++) Lamps[i] = 0;
  ServeBall = 1; for (int b = 2; b >= 0; b--) PlaceBallAtPlunger(b, 1);
  DrawBallPicture();
  ram[0x72] = 0x1F; ram[0x86] = 0x80;
  LoadTiles(0x40, 6); SetSpriteBanks(0x40);
  TiltLeft = 2; TiltClock = 60; MaxVX = 4; MaxVY = 5;
  MessageIdle = Message = Player;
  SetSplitHandler(0); SetSplits(); CopySplits();
  for (int i = 0; i < 4; i++) ram[0x67B + i] = 0;
  for (int i = 0; i < 8; i++) ram[0x648 + i] = 0;
  for (int i = 0; i < 16; i++) ram[0x7D5 + i] = 0;
  ram[0xBC] = ram[0xC6] = ram[0xC8] = DialAnimation = ram[0xE2] = MultiReady = HeldBall = ram[0xFC] = PopupPic[0] = PopupPic[1] = 0xFF;
  PlayMusic(8);
  if (BallNumber) ChooseMusic();
  MovePictureParts();
}
static void StartBall(void) {                                  /* E:9377 */
  StopAndClear(); AllDark(); Mirror(1);
  for (int i = 0x5D; i < 0x100; i++) ram[i] = 0;
  PutTablePicture();
  LoadForPlayer();
  SetUpTable();
  LanePost = (NextRandom() & 7) | 8;
  Speed = 1; if (ram[0xE7]) { Speed = ram[0xE7]; ram[0xE7] = 0; }
  DrawPlunger(PlungerPull);
  BallsToServe = ram[0xFD] = ram[0xD4] = JailOpen = KickbackLoaded = JailDoor = ram[0xF0] = 1;
  BonusX = ram[0xC5] = GearCount = RampCount = LoopTimer = 0;
  ram[0xE9] = 2;
  SpeechWanted = Celebration = ObjectStage = KickPicture[0] = GearFlash = LockHoles = ram[0xEE] = ram[0xFE] = 0xFF;
  hw_write(SND_CHN, 0x0F);
  for (int i = 0; i < 4; i++) ram[0x6EF + i] = E(0x9430 + i);
  ram[0xA8] = E(0x9430);
  for (int i = 0; i < 14; i++) ram[0x45E + i] = 0x24;
  UpdateLamps();
  ScoreDirty = MessageTimer = FrameCount = 0;
  if (Speed != 1) { ShowMessage(0x0E); PlayMusic(3); }
  PickMessageText(); SendText(); FrameCount++; PickMessageText(); SendText();
  StartScreenNarrow(4);
}
static void ReadyFrame(void) { SplitTiles(0x64, 0x40); SetBgBanks(0x40); OnlyStars(); ReadPads(); }                  /* E:9341 */
static void ReadyFades(void) {                                 /* E:9312 */
  ReadyFrame(); SoundFrame();
  u8 dark = Fade(GameState < 0x1E, GameState + 2, 0);
  PlayerColour(dark); PlayerSpriteColours();
  if (GameState == 0x1C) { GreySpriteColours(); PlayerSpriteColours(); }
  if (GameState == 0x22) StartBall();
}
static void ReadyWaits(void) { ReadyFrame(); SoundFrame(); if (GoOn()) GameState = 0x20; }                           /* E:9365 */

/* ---- the bonus count ----------------------------------------------------------------------------------------------------------------------
 * Speed times multiplier: first the sum is shown growing, then it is paid out, 1000 points at a time. */
#define Digits (&ram[0x180])                            /* two rows of tiles, 33 apart */
static void PutDigit(u8 d) {                                   /* F:E97E */
  d &= 15;
  if (d) ram[0x32] = d; else d = ram[0x32] ? 0 : 0x29;         /* leading zeros are blank */
  u8 at = ram[0x2C];
  for (int i = 0; i < 2; i++) { Digits[at + i] = A(0xB27B + 4 * d + i); Digits[at + 33 + i] = A(0xB27D + 4 * d + i); }
  ram[0x2C] += 2;
}
static void PutTwoDigits(u8 bcd) { PutDigit(bcd >> 4); PutDigit(bcd); }
static void PutComma(void) { u8 at = ram[0x2C]++; Digits[at] = ram[0x32] ? 0x56 : 0; Digits[at + 33] = ram[0x32] ? 0x57 : 0; }
static void BonusNumbers(void) {                               /* F:E825 */
  ram[0x2C] = ram[0x32] = ram[0x31] = 0; ram[0x30] = Speed;
  PutTwoDigits(Bcd(Speed));
  PutDigit((Counted & 0x7F) + 1);
  if (Counted & 0x80) { ram[0x30] = ToGoLo; ram[0x31] = ToGoHi; }
  else for (int i = Counted; i; i--) { int s = ram[0x30] + Speed; if (s >= 100) { s -= 100; ram[0x31]++; } ram[0x30] = (u8)s; }
  ram[0x32] = 0;
  PutDigit(Bcd(ram[0x31])); PutTwoDigits(Bcd(ram[0x30])); PutComma(); PutTwoDigits(Bcd(0));
  const u8 *s = &Scores[Player * 4];
  ram[0x32] = 0;
  PutTwoDigits(Bcd(s[0])); PutComma(); PutTwoDigits(Bcd(s[1]));
  u8 d = Bcd(s[2]); PutDigit(d >> 4); PutComma(); PutDigit(d); PutDigit(Bcd(s[3]) >> 4);
}
static void SendNumbers(void) {                                /* F:E7A3 */
  static const u16 to[8] = { 0x2511, 0x25B0, 0x264D, 0x274D, 0x2531, 0x25D0, 0x266D, 0x276D }; static const u8 n[4] = { 4, 2, 11, 16 }; hw_spend(12);
  int x = 0;
  for (int k = 0; k < 8; k++) { PpuAt(to[k]); for (int i = n[k & 3]; i; i--) { PpuPut(Digits[x++]); hw_spend(8); } }
}
void ResetCountSound(void) { for (int i = 0; i < 10; i++) ram[0x66 + i] = F(0xE5B4 + i); }                    /* F:E5A9 */
/* F:EEA6. The effect of the count is the only one that lies in memory, $0066: its pitches rise with every step. */
void CountSound(void) {
  SoundCh0 = SoundCh1 = 0x1C;
  if (!ram[0x6A] && --ram[0x69] < 0xF0) { ResetCountSound(); return; }
  ram[0x6A]--;
  if (!ram[0x6C]) ram[0x6B]--;
  ram[0x6C]--;
  if (!ram[0x6E]) ram[0x6D]--;
  ram[0x6E]--;
}
static void StepSound(u8 n) { u8 s = (u8)(n << 1) + 0x46 + (n >> 7); SoundCh0 = s; SoundCh1 = s < 0x4E ? s + 2 : s; SoundCh3 = 0x26; }   /* F:EF9C */
static void FirstStepSound(void) { if (BonusX) { StepSound(0); StateTimer = 1; } }                                    /* F:EF8C */
static void GameOver(void);
/* F:E5E6. Whose ball is next? look: only find out. */
static void NextPlayer(bool look) {
  if (!ExtraBalls) {
    if (Player != LastPlayer) Player++;
    else { Player = 0; if (++BallNumber >= 3) { if (!look) GameOver(); return; } }
  }
  if (look) return;
  if (ExtraBalls) ExtraBalls--;
  ScrollX = 0;
  OnlyStars(); OpenReady();
}
void OpenBonusCount(void) {                                    /* F:E554 */
  ClearForStars(); PlayMusic(0); AllDark();
  SaveForPlayer();
  PrintTexts(0x4E, 5); PutPicture(7); PutPicture(0x13);
  Counted = ram[0x3AF] = 0; StateTimer = 30;
  u8 p = Player, b = BallNumber;
  NextPlayer(true); ReadyPicture();                            /* the picture that comes after the count is built now */
  BallNumber = b; Player = p;
  SetBgBanks(0x40); ScrollX = 0xFF;
  BonusNumbers(); SendNumbers(); ResetCountSound(); FirstStepSound();
  StartScreen(0x2E);
}
static void CountEnd(void) { OnlyStars(); SoundFrame(); }                                                            /* F:E64B */
static void CountFades(void) {                                 /* F:E5BE */
  SendColours(); SendNumbers(); ShowPicture();
  if (GameState == 0x32 && StateTimer) StateTimer--;
  else {
    PlayerColour(Fade(GameState < 0x30, GameState + 2, 7)); GreySpriteColours(); PlayerSpriteColours();
    if (GameState == 0x34) { NextPlayer(false); return; }
  }
  BonusNumbers(); CountEnd();
}
static void AfterCount(u8 state) { GameState = state; ScrollY = 2; StateTimer = 30; }
static void CountStep(void) {                                  /* F:E8B8 */
  if (--StateTimer) return;
  StateTimer = 20;
  if (!(Counted & 0x80)) {
    if (Counted == BonusX) { ToGoLo = ram[0x30]; ToGoHi = ram[0x31]; Counted |= 0x80; } else { Counted++; StepSound(Counted); }
    return;
  }
  if (PadPressed) ram[0x3AF] = 7;                              /* faster */
  StateTimer = 1;
  if (!ToGoLo && !ToGoHi) {
    if (ExtraBalls) AfterCount(0x0C);
    else if ((BonusTargets == 0xFF || BallNumber == 2) && ram[0xE7]) AfterCount(0x4E);
    else { GameState += 2; StateTimer = 30; }
    return;
  }
  if (ToGoLo) ToGoLo--; else { ToGoLo = 99; ToGoHi--; }
  ClearFrameScore(); CountSound(); ScoreAdd[2] = 10; BankFrameScore();
}
static void CountRuns(void) {                                  /* F:E627 */
  SendColours(); SendNumbers(); ShowPicture(); ReadPads();
  int more = ram[0x3AF];
  do CountStep(); while (ToGoLo | ToGoHi && --more >= 0);
  BonusNumbers(); CountEnd();
}
static void BlinkLine(u8 text) {                               /* F:E6CA */
  if (StateTimer & 0x1F || !(FrameCount & 0x18)) text = 0;
  PpuAt(0x26C5); for (int i = 0; i < 0x36; i++) PpuPut(F(0xE6F1 + text + i));
  ShowPicture();
}
static void SpeedBonus(void) {                                 /* F:E65E: the kept speed is counted once more */
  BlinkLine(0x6C);
  if (StateTimer & 0x1F) { if (!--StateTimer) StateTimer = 0xE0; }
  else if (!((u8)(FrameCount + 12) & 0x1F)) {
    StateTimer -= 0x20;
    if (StateTimer) SoundCh0 = 0x1E;
    else { Counted = ram[0xE7] = 0; FirstStepSound(); StateTimer = 20; GameState = 0x30; ResetCountSound(); }
  }
  CountEnd();
}
static void ShootAgain(void) {                                 /* F:E6A5 */
  BlinkLine(0x36);
  if (StateTimer) { if (!--StateTimer) PlayMusic(3); }
  else if (!MusicPlays()) { GameState = 0x32; StateTimer = 0x32; }
  CountEnd();
}

/* ---- game over: a picture that falls towards us --------------------------------------------------------------------------------------------- */
static void OpenResults(void);
#define ZoomClock ram[0x61]
#define BounceClock ram[0x62]
#define Size      FlipLeftRight[0]                      /* and one byte of fraction */
#define Squeeze   ram[0x5D]
static void ZoomLine(void) {                                   /* 4:AA3F. A row of the picture in this size, run-length packed */
  int n = FlipUpper; u16 p = (u16)(rom8(4, 0xAA84 + n) | rom8(4, 0xAA99 + n) << 8); u8 y = FrameCount & 1 ? 0 : rom8(4, 0xAAAE + n);
  for (int x = 0; x < 128; ) {
    u8 c = mem(4, p + y++);
    if (!(c & 0x80)) { ram[0x140 + x++] = c; continue; }
    c &= 0x7F;
    u8 count = mem(4, p + y++);
    do { ram[0x140 + x++] = c; if (x == 128) return; if (c && c != 0x1A) c++; } while (--count);
  }
}
static bool Zoom(void) {                                       /* 0:BD23. False: over */
  u8 b = BounceClock, t = ZoomClock;
  if (!(b & 0x80)) BounceClock++;
  if (!(t & 0x80)) ZoomClock++;
  ScrollY = 0xD0 - (rom8(14, 0x8000 + b) >> 2);
  int size = (Size << 8 | FlipLeftRight[1]) - (t >> 1);
  FlipLeftRight[1] = (u8)size;
  if (size < 0) { OpenResults(); return false; }
  Size = (u8)(size >> 8);
  if (Size == 3) ZoomClock = (FrameCount >> 3 & 1) + 1; else if (Size == 2) ZoomClock = 0x60;
  if (!(FrameCount & 1)) {
    int c = FlipUpper < 7 ? FlipUpper : 7;
    Colours[1] = A(0xBDAA + c); Colours[2] = A(0xBDB2 + c); Colours[3] = A(0xBDBA + c);
    FlipUpper = Size;
  }
  u8 page = FrameCount & 2;                                    /* one of two screens is shown, the other one written */
  PpuCtrl = page ^ 0x8A; Squeeze = (u8)(page << 2) ^ 0x29;
  hw_write(PPUCTRL, PpuCtrl);                                  /* the call into another bank does that */
  ZoomLine();
  return true;
}
static void GameOver(void) {                                   /* 0:B155 */
  StopClearDark(); Mirror(1);
  PlayMusic(2); GreySpriteColours();
  SetBgBanks(0x3E);
  ZoomClock = BounceClock = 0; Size = FlipUpper = 0x14; FlipLeftRight[1] = 0xFF;
  if (Zoom()) StartScreen(0x3A);
}
static void GameOverFrame(void) {                              /* 0:B179 */
  PpuAt((u16)(Squeeze << 8 | (FrameCount & 1) << 7));
  for (int i = 0; i < 128; i++) PpuPut(ram[0x140 + i]);
  SendColours(); ShowPicture(); ReadPads(); SoundFrame(); OnlyStars();
  if (PadPressed) OpenResults(); else Zoom();
}

/* ---- several players: the results --------------------------------------------------------------------------------------------------------------- */
static void OpenNames(void);
static void EnterScores(void);
static void Digit(u8 d) {                                      /* E:923A */
  d = (d & 15) + '0';
  if (d != '0') { LastDigit = d; PrintLetter(d); } else PrintLetter(LastDigit == '0' ? ' ' : '0');
}
static void Comma(void) { if (LastDigit == '0') TextX++; else PrintLetter(','); }                                    /* E:9223 */
static void OpenResults(void) {                                /* E:9079 */
  ClearTable();
  if (!LastPlayer) { EnterScores(); return; }
  PutTwoPictures();
  for (int i = 0; i < 16; i++) { Colours[i] = E(0x9251 + i); Colours[16 + i] = 0x0F; }
  TextY = 0x21; TextX = 0x24;
  for (int i = 0; i < 12; i++) PrintLetter(E(0x920F + i));
  for (int p = LastPlayer; p >= 0; p--) {
    const u8 *s = &Scores[p * 4]; u8 d;
    PrintAt(E(0x921B + p), E(0x921F + p), (u8)('1' + p)); PrintLetter('.');
    LastDigit = '0';
    d = Bcd(s[0]); Digit(d >> 4); Digit(d); Comma();
    d = Bcd(s[1]); Digit(d >> 4); Digit(d);
    d = Bcd(s[2]); Digit(d >> 4); Comma(); Digit(d);
    d = Bcd(s[3]); Digit(d >> 4); Digit(d);
  }
  hw_read(PPUSTATUS);
  PpuAt(0x23C0); for (int i = 0; i < 64; i++) PpuPut(E(0x91CF + i));
  int best = 0;                                                /* with equal scores the one who played first */
  for (int p = 1; p <= LastPlayer; p++)
    for (int i = 0; i < 4; i++) { u8 a = Scores[best * 4 + i], b = Scores[p * 4 + i]; if (a != b) { if (a < b) best = p; break; } }
  ram[0x39D] = A(0xA6D0 + best);
  hw_read(PPUSTATUS);
  PpuAt((u16)(0x2300 | E(0x91C3 + best)));
  for (int i = 0; i < 8; i++) PpuPut(E(0x91C7 + best));
  for (int i = 0; i < 8; i++) PpuPut(E(0x91CB + best));
  StateTimer = 100;
  StartScreen(0x56);
}
static void ResultsFrame(void) {                               /* E:9261 */
  SplitTiles(0x6B, 0x40); SoundFrame(); ReadPads();
  u8 c = ram[0x39D] = (ram[0x39D] & 15) | E(0x92B8 + Tick4());
  ram[0x39C] = c >= 0x20 ? c - 0x20 : 0x0F;
  if ((!(FrameCount & 7) && !--StateTimer) || (StateTimer < 40 && PadPressed)) EnterScores();
}

/* ---- the best ten --------------------------------------------------------------------------------------------------------------------------------- */
static void OpenBestTen(void);
static void EnterScores(void) {                                /* F:E4AB */
  StopClearDark();
  for (Player = 0;; Player++) {
    NewEntry[0] = Player; NewEntry[1] = NewEntry[2] = NewEntry[3] = ' ';
    for (int i = 0; i < 4; i++) { u8 d = Bcd(Scores[Player * 4 + i]); NewEntry[4 + 2 * i] = (d >> 4) + '0'; NewEntry[5 + 2 * i] = (d & 15) + '0'; }
    for (int i = 4; i < 11 && NewEntry[i] == '0'; i++) NewEntry[i] = ' ';
    for (int at = 10 * ENTRY; at; at -= ENTRY) {               /* rises as long as it is better; the last of the eleven is lost */
      u8 *up = &Entries[at - ENTRY], *me = &Entries[at]; int d = 0;
      for (int i = 4; i < 12 && !d; i++) d = me[i] - up[i];
      if (d <= 0) break;
      for (int i = 0; i < ENTRY; i++) { u8 t = up[i]; up[i] = me[i]; me[i] = t; }
    }
    if (Player == LastPlayer) break;
  }
  PlayMusic(0x0F);
  OpenNames();
}
/* 8:AD61. The three letters, the one that is asked for blinks */
static void NameLetters(void) {
  if (LetterAt != 3) Letters[LetterAt] = rom8(8, 0xAD5F + (FrameCount >> 3 & 1));
  for (int i = 0; i < 3; i++) { u8 n = LetterNumber(Letters[i]); for (int k = 0; k < 4; k++) ram[0x100 + 2 * i + (k & 1) + (k & 2) * 3] = Glyph(n, k); }
}
/* 1:DD34. The letter under the cursor shines: six tiles of the picture */
static void LightLetter(void) {
  u8 x = MessageIdle % 7, y = MessageIdle / 7; int at = 0x2900 + rom8(1, 0xDD8B + x) + rom8(1, 0xDD92 + y) + (rom8(1, 0xDD96 + y) << 8);
  ram[0x75] = (u8)at; ram[0x76] = (u8)(at >> 8);
  for (int i = 0; i < 6; i++) ram[0x77 + i] = 0;
  int k = ScoreDirty & 0x80 || --ScoreDirty & 0x80 ? 0 : 1;
  const int from = 0xB2A3 + 4 * MessageIdle;
  ram[0x77 + k] = A(from); ram[0x7A + k] = A(from + 1); ram[0x78 + k] = A(from + 2); ram[0x7B + k] = A(from + 3);
}
static void SendLetter(void) {                                 /* 0:AD9E */
  u16 at = (u16)(ram[0x76] << 8 | ram[0x75]);
  hw_write(PPUCTRL, 0x0C);
  PpuAt(at); for (int i = 0; i < 3; i++) PpuPut(ram[0x77 + i]);
  PpuAt((u16)((at & 0xFF00) | (u8)(at + 1))); for (int i = 0; i < 3; i++) PpuPut(ram[0x7A + i]);
  hw_write(PPUCTRL, 8);
}
static void OpenNames(void) {                                  /* 1:D7F3 */
  ClearForStars();
  LoadTiles(0x44, 2); SetBgBanks(0x40); SetSpriteBanks(0x44);
  int n = 0;
  while (n < 10 && Entries[n * ENTRY] >= 4) n++;               /* a new one still has the player's number instead of a name */
  if (n == 10) { OpenBestTen(); return; }
  Player = Entries[n * ENTRY]; Rank = (u8)n;
  u8 stage = ram[0x20 + Player];
  Entries[n * ENTRY + 3] = stage == 0xFF ? 3 : (stage & 0x70) >= 0x40 ? 1 : 0;
  AllDark();
  PrintTexts(0x30, 6); PutPicture(6);
  LetterAt = ram[0x61] = PlungerRelease = MessageIdle = ScoreDirty = 0;
  ram[0x70] = 0x2A; ram[0x71] = 0x4C; ram[0x72] = 0x80;
  Letters[0] = Letters[1] = Letters[2] = '-';
  if (Rank == 9) { PrintAt(1, 0x23, 'x'); PrintLetter('y'); } else { PrintAt(1, 0x23, Rank + '1'); PrintLetter('z'); }           /* 8:ADA3 */
  PrintText((u8)(Rank * 2 + 0x32));
  NameLetters(); LightLetter();
  StateTimer = 200;
  StartScreen(0x22);
}
static void NamePicture(void) {                                /* 0:A6D4 */
  PpuAt(0x2305); for (int i = 0; i < 6; i++) PpuPut(ram[0x100 + i]);
  PpuAt(0x2325); for (int i = 6; i < 12; i++) PpuPut(ram[0x100 + i]);
  SendColours(); ShowPicture();
  OamNext = 4; DrawCursor();
}
static void NameFades(void) {                                  /* 0:A687 */
  NamePicture();
  PlayerColour(Fade(GameState < 0x24, GameState + 2, 3));
  u8 c = ram[0x399]; ram[0x3A4] = c; ram[0x3A6] = c + 0x10; ram[0x3A5] = ram[0x398];
  GreySpriteColours(); PlayerSpriteColours(); SoundFrame();
}
static void NameDone(void) {                                   /* 0:A7F4 */
  u8 *e = &Entries[Rank * ENTRY];
  e[3] |= Player << 2;
  for (int i = 0; i < 3; i++) e[i] = (Letters[i] == '-' ? ' ' : Letters[i]) | 0x80;                                  /* bit 7: from this game */
  OpenNames();
}
static void Toward(u8 *at, u8 to) { if (*at != to) { PlungerRelease++; *at += *at < to ? 2 : -2; } }
static void NameFrame(void) {                                  /* 0:A711 */
  SendLetter(); NamePicture(); ReadPads(); SoundFrame();
  if (!(FrameCount & 15) && !--StateTimer) { NameDone(); return; }
  if (PadPressed) StateTimer = 200;
  u8 n = ram[0x61];                                            /* 28 places in four rows of 7: 26 letters, back, done */
  if (PadPressed & 2) n = n ? n - 1 : 27;
  if (PadPressed & 1) n = n + 1 == 28 ? 0 : n + 1;
  if (PadPressed & 8) n = n >= 7 ? n - 7 : n + 21;
  if (PadPressed & 4) n = n + 7 < 28 ? n + 7 : n - 21;
  ram[0x61] = n;
  Toward(&ram[0x70], A(0xAD66 + n)); Toward(&ram[0x71], A(0xAD82 + n));
  if (PadPressed & PAD_A && ScoreDirty & 0x80) {
    PlungerPull = 4;
    if (n == 27) { NameDone(); return; }
    if (n == 26) { if (LetterAt) { SoundCh3 = 0x18; if (LetterAt != 3) Letters[LetterAt] = '-'; Letters[--LetterAt] = '-'; } }
    else if (LetterAt < 3) { SoundCh3 = 0x22; MessageIdle = n; ScoreDirty = 8; Letters[LetterAt++] = n + 'A'; }
    else SoundCh3 = 0x40;
  }
  NameLetters(); LightLetter(); Stars(); HideSprites(OamNext);
}
/* 0:AA3D. The marks of the ones who won the game blink */
static void BestMarks(void) {
  u8 c = A(0xAA71 + Tick4());
  for (int i = 0; i < 10; i++) { u8 m = Entries[i * ENTRY + 3]; ram[0x110 + i] = m & 1 ? c : 0; ram[0x11A + i] = m & 2 ? c : 0; }
}
static void OpenBestTen(void) {                                /* 0:A8A5 */
  StopClearDark(); PlayMusic(1);
  LoadTiles(0x40, 9); SetBgBanks(0x40);
  LoadGlyphs(0x05, GLYPH_LOW); LoadGlyphs(0x19, GLYPH_HIGH); LoadGlyphs(0x1E, GLYPH_BOTH); LoadGlyphs(0x23, GLYPH_HIGH); LoadGlyphs(0x28, GLYPH_BOTH);
  PutTwoPictures();
  for (int i = 0; i < 32; i++) Colours[i] = A(0xB101 + i);
  u8 *attr = &ram[0x110], *used = &ram[0x128];                 /* colours of the picture, one byte for 4 x 4 tiles */
  for (int i = 0; i < 28; i++) attr[i] = 0x55;
  PpuAt(0x21C6);
  for (int row = 0x31, x = 0; row < 0x3B; row++, x++) {
    u8 glow = 0;
    if (Entries[x] & 0x80) {                                   /* from this game: in the colour of the player; two rows can share one */
      u8 k;
      if (!(row & 1) && Entries[(u8)(x - ENTRY)] & 0x80) k = ram[0x33] + 1;
      else if (row & 1 && Entries[x + ENTRY] & 0x80) k = ram[0x33] = (used[0] | used[1]) & 0x80 ? 2 : 0;
      else for (k = 0; used[k] & 0x80; ) k++;
      used[k] = 0xFF;
      u8 m = Entries[x + 3]; Entries[x + 3] = m & 3; ram[0x34 + k] = A(0xA6D0 + (m >> 2));
      glow = A(0xAA75 + k);
      u8 keep = A(0xAA4A + row), set = A(0xAA85 + k) & A(0xAA48 + row), at = A(0xAA58 + row);
      for (int i = 0; i < 8; i++) attr[at + i] = (attr[at + i] & keep) | set;
    }
    if (row == 0x3A) { PpuPut(0x31 + glow); PpuPut(0x30 + glow); } else { hw_read(PPUDATA); PpuPut((u8)(row + glow)); }
    PpuPut(0x55 + glow);
    for (int left = 12; left; left--, x++) {
      u8 c = 0;
      if (left != 9) { c = Entries[x] & 0x7F; c = c == ' ' ? 0 : (c >= 'A' ? c - 7 : c) + glow; PpuPut(c); if (left != 4 && (left != 7 || !c)) { if (left == 7) PpuPut(0); continue; } c = glow + 0x58; }
      else PpuPut(0);
      PpuPut(c);
    }
    for (int i = 0; i < 14; i++) hw_read(PPUDATA);
  }
  for (int i = 0; i < 3; i++) { u8 at = A(0xAA93 + i); attr[at] = (attr[at] & 0xCC) | 0x22; }
  PpuAt(0x23D8); for (int i = 0; i < 24; i++) PpuPut(attr[i]);
  ram[0x394] = ram[0x39C] = 0;
  BestMarks();
  for (int i = 0; i < 0x82; i++) Entries[i] &= 0x7F;
  StateTimer = 200;
  StartScreen(0x3E);
}
static void BestTenFrame(void) {                               /* 0:AEEC */
  SendColours();
  hw_write(PPUCTRL, 0x0C);
  PpuAt(0x21CC); for (int i = 0; i < 10; i++) PpuPut(ram[0x110 + i]);
  PpuAt(0x21CD); for (int i = 10; i < 20; i++) PpuPut(ram[0x110 + i]);
  ShowPicture(); SetBgBanks(0); Delay(0xA0, 7); SetBgBanks(0x40);
  for (int i = 0; i < 4; i++) ram[0x34 + i] = (ram[0x34 + i] & 15) | A(0xAF86 + (FrameCount >> 2 & 7));
  ram[0x395] = ram[0x34]; ram[0x396] = ram[0x35]; ram[0x39D] = ram[0x36]; ram[0x39E] = ram[0x37];
  BestMarks(); ReadPads(); SoundFrame();
  if (StateTimer >= 150) { if (!(FrameCount & 3)) StateTimer--; }
  else if (GoOn()) { Page = 7; NextScreen(); }
}

/* ---- pause ------------------------------------------------------------------------------------------------------------------------------------------- */
static u8 M(int a) { return rom8(1, a); }
static void HideAll(void) { HideSprites(4); OamPage[0] = 0xF8; }
void OpenPause(void) {                                         /* 1:C5BD */
  PauseHold = GameState; GameState = 0xFF;
  hw_write(PPUMASK, 0); hw_write(SND_CHN, 0);
  ram[0xE3] = FrameCount;
  HideAll(); SetSpriteBanks(0x18); SendColourSet(0x20, 0x20, 0x20);
  ram[0x34] = 0;
  StartScreen(0x3C);
}
static void PauseFrame(void) {                                 /* 1:C5EB. Music and effects can be switched here. */
  ShowPicture(); ReadPads();
  for (int i = -3; i < 0x60; i++) {
    u8 x = (u8)i, v = M(0xC6EF + x);
    if (x < 0x20 && (x & 3) == 2 && !(SoundOn & M(0xC6ED + v))) v = 3;
    OamPage[x] = v;
  }
  u8 n = ram[0x34];
  if (PadPressed & 2) n = n ? n - 1 : 1;
  if (PadPressed & 1) n = n + 1 < 2 ? n + 1 : 0;
  ram[0x34] = n;
  if (PadPressed & PAD_A) SoundOn ^= M(0xC6ED + n);
  for (int i = 0; i < 40; i++) OamPage[128 + i] = M(0xC6C5 + i) + ((i & 3) == 2 ? FrameCount >> 1 & 3 : (i & 3) == 3 ? M(0xC6C3 + n) : 0);
  if (!(PadPressed & PAD_START)) return;
  StopScreen(); HideAll();
  if (PauseHold) { StageAfterPause(); SetSpriteBanks(0x40); }
  else {
    SendColourSet(0, 0x80, 0x20); SetSpriteBanks(0x40);
    SetSplits(); CopySplits(); ShakeCamera(); DrawPlunger(PlungerPull);
    FrameCount = ram[0xE3];
  }
  hw_write(MMC3_IRQOFF, 0); hw_write(MMC3_IRQON, 0); hw_write(SND_CHN, 0x0F);
  GameState = PauseHold; PauseHold = 0;
}

/* ---- E:88DC. Switched on ------------------------------------------------------------------------------------------------------------------------------------- */
void Reset(void) {
  hw_write(PPUCTRL, 8); hw_write(PPUMASK, 0); PpuCtrl = 0;
  hw_write(0x4010, 0); hw_write(JOY2, 0x40); hw_write(MMC3_IRQOFF, 0);
  hw_read(PPUSTATUS);
  for (int i = 0; i < 16; i++) { hw_write(PPUADDR, 0x10); hw_write(PPUADDR, 0x10); }
  hw_wait_blank(); hw_wait_blank();
  PrgBank = 0;
  ram[0x11] = 0xA0; hw_read(SND_CHN);
  ClearGameMemory(); hw_spend(20000); ClearTiles();
  GameState = 0xFF;
  for (int i = 0x16; i >= 0; i--) hw_write((u16)(0x4000 + i), 0);
  hw_write(SND_CHN, 0x0F);
  SoundOn = SoundOnSaved = 7; LastPlayer = 0; MenuDir = 0; MenuY = 0x18; Page = 7;             /* 4:A99B */
  for (int i = 0; i < 0x82; i++) Entries[i] = rom8(4, 0xA9BD + i);
  ResetJackpot(); PlayMusic(1);
  OpenTextPage();
}

/* ---- F:FF4F. Sixty times a second ------------------------------------------------------------------------------------------------------------------------------- */
static void DuringSpeech(void) {                               /* F:FEB0: the processor is busy with a voice; picture and music go on */
  hw_write(OAMADDR, 0); hw_write(OAMDMA, 2);
  FrameCount++;
  hw_write(MMC3_IRQLATCH, ram[0x470]); hw_write(MMC3_IRQRELOAD, 1); hw_write(MMC3_IRQON, 1);
  hw_read(PPUSTATUS); hw_write(PPUSCROLL, ScrollX); hw_write(PPUSCROLL, ScrollY + 0x80);
  SetBgBanks(8);
  FlashPolice(); SetSplits(); SoundFrame(); CopySplits(); hw_spend(560);
}
void Nmi(void) {
  u8 s = GameState;
  if (s & 0x80) { hw_read(JOY2); SoundTick(); return; }        /* a screen is being built */
  if (s == 0x46) { DuringSpeech(); return; }
  if (s == 0x02) { hw_write(OAMADDR, 0); hw_write(OAMDMA, 2); FrameCount++; SignPicture(); SoundFrame(); return; }
  FrameCount++;
  hw_write(PPUCTRL, 8); hw_write(PPUMASK, 0); hw_write(OAMADDR, 0); hw_read(PPUSTATUS); hw_write(OAMDMA, 2);
  hw_spend(40);
  switch (s) {
    case 0x00: case 0x04: PlayNmi(); break;
    case 0x06: case 0x08: case 0x0A: SignFrame(); break;
    case 0x0C: ShootAgain(); break;
    case 0x0E: case 0x12: TitleFades(); break;
    case 0x10: TitleWaits(); break;
    case 0x14: case 0x18: case 0x1A: MenuFades(); break;
    case 0x16: MenuWaits(); break;
    case 0x1C: case 0x20: ReadyFades(); break;
    case 0x1E: ReadyWaits(); break;
    case 0x22: case 0x26: NameFades(); break;
    case 0x24: NameFrame(); break;
    case 0x2E: case 0x32: CountFades(); break;
    case 0x30: CountRuns(); break;
    case 0x34: case 0x38: TextPageFades(); break;
    case 0x36: TextPageWaits(); break;
    case 0x3A: GameOverFrame(); break;
    case 0x3C: PauseFrame(); break;
    case 0x3E: BestTenFrame(); break;
    case 0x4E: SpeedBonus(); break;
    case 0x56: ResultsFrame(); break;
    default: StageNmi(s);
  }
}
