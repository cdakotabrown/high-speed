/* Sending things to the picture unit: colours, tile banks, scrolling, and the interrupts that split the picture.
 * The background uses four 1 KiB banks (registers 2-5) at $0000, sprites two 2 KiB banks (registers 0 and 1) at $1000. */
#include "game.h"

static u8 E(int a) { return rom8(14, a); }
static u8 F(int a) { return rom8(15, a); }

/* F:FC40. Counts down; used to change registers in the middle of the picture. */
void Delay(u8 x, u8 y) { hw_spend(5 * ((x ? x : 256) + 256 * ((u8)(y - 1))) + 5 * y + 12); }

static void Bank(u8 reg, u8 bank) { hw_write(MMC3_SELECT, reg); hw_write(MMC3_DATA, bank); }
void SetBgBanksNow(u8 first) { for (int i = 0; i < 4; i++) Bank((u8)(0xC2 + i), (u8)(first + i)); }                 /* 0:BE51 */
void SetBgBanks(u8 first) { hw_write(PPUCTRL, 8); SetBgBanksNow(first); hw_write(PPUCTRL, PpuCtrl); }                 /* F:FBE8 */
void SetSpriteBanks(u8 first) { hw_write(PPUCTRL, 8); Bank(0xC0, first); Bank(0xC1, (u8)(first + 2)); hw_write(PPUCTRL, PpuCtrl); }  /* F:FC19 */

void SendColours(void) { PpuAt(0x3F00); hw_spend(15); for (int i = 0; i < 32; i++) { PpuPut(Colours[i]); hw_spend(6); } }          /* F:FC47 */
/* F:F8BC. Some colours out of the table at F:F8DB, sent during the next blank. */
void SendColourSet(u8 at, u8 set, u8 count) {
  hw_wait_blank(); hw_wait_blank();
  PpuAt((u16)(0x3F00 | at));
  do PpuPut(F(0xF8DB + set++)); while (--count);
}
/* F:FA91. The picture starts at the top left of the first screen, moved by ScrollX and ScrollY. */
void ShowPictureAt(u8 low) {
  hw_write(PPUADDR, low);
  hw_write(PPUSCROLL, ScrollX); hw_write(PPUSCROLL, ScrollY); hw_write(PPUCTRL, PpuCtrl); hw_write(PPUMASK, PpuMask);
}
void ShowPicture(void) { hw_read(PPUSTATUS); hw_write(PPUADDR, 0x20); ShowPictureAt(0); }

/* F:FA2E. Moves the sprites from `from` on below the picture; 0 = the list is full, nothing to do. */
void HideSprites(u8 from) { for (int s = from; s && s < 256; s += 4) OamPage[s] = 0xF8; }
static void HideAllSprites(void) { for (int s = 0; s < 256; s += 4) OamPage[s] = 0xF8; }                              /* F:FA2A */
/* F:FA00 */
void ClearScreens(void) {
  HideAllSprites();
  for (int page = 0x20; page < 0x30; page += 4) {
    hw_read(PPUSTATUS); PpuAt((u16)(page << 8));
    for (int i = 0; i < 1024; i++) PpuPut(0);
  }
  ScrollX = ScrollY = 0;
}
/* F:FA73. No picture and no interrupts: big things can be sent. State $FF lets only the sound go on. */
void StopScreen(void) {
  GameState = 0xFF;
  hw_write(PPUCTRL, 8); PpuCtrl = 0x88; hw_write(PPUMASK, 0); PrgBank = 0;
  hw_write(PPUCTRL, PpuCtrl);
}
void StopAndClear(void) { StopScreen(); ClearScreens(); }                                                             /* 0:A882 */
void AllDark(void) { for (int i = 0; i < 32; i++) Colours[i] = 0x0F; FadeStep = 0; }                                  /* 0:A58A */
void StopClearDark(void) { StopAndClear(); AllDark(); }                                                              /* 0:A87C */
static void Start(u8 state, u8 mask) { PpuCtrl = 0x88; PpuMask = mask; hw_write(PPUCTRL, 0x88); GameState = state; }
void StartScreen(u8 state) { Start(state, PICTURE_ON); }                                                             /* F:FA5F */
void StartScreenNarrow(u8 state) { Start(state, NO_LEFT_COLUMN); }                                                   /* F:FA5B: without the leftmost 8 pixels */

/* 0:B0A8, E:9A3F. One step of fading a colour set in or out; `next` is the state that follows. Returns how much darker the
 * picture is than the set. */
u8 Fade(bool in, u8 next, u8 colours) {
  if (in) { if (++FadeStep == 0x13) GameState = next; } else if (--FadeStep == 0) GameState = next;
  ram[0x2D] = colours;                                         /* PlaySpeech picks that up by mistake */
  u8 dark = 0x40 - (u8)(FadeStep << 2 & 0xF0);
  u16 set = (u16)(rom8(0, 0xB0C9 + colours) | rom8(0, 0xB0D1 + colours) << 8);
  for (int i = rom8(0, 0xB0D9 + colours); i >= 0; i--) { u8 c = romp(0, set + i); Colours[i] = c >= dark ? c - dark : 0x0F; }
  return dark;
}
/* 0:A6B6. The player's own colour, in two shades */
void PlayerColour(u8 dark) {
  u8 c = rom8(0, 0xA6D0 + Player);
  c = c >= dark ? c - dark : 0x0F;
  ram[0x399] = c; ram[0x398] = c >= 0x20 ? c - 0x20 : 0x0F;
}
void PlayerSpriteColours(void) { u8 c = rom8(0, 0xA6D0 + Player); ram[0x3A0] = c; ram[0x3A1] = c - 0x10; ram[0x3A2] = c - 0x10 - 0x10; }   /* 0:A435 */
void GreySpriteColours(void) { ram[0x3A0] = 0x30; ram[0x3A1] = 0x10; ram[0x3A2] = 0; }                                /* F:E793 */

/* ---- the split picture of play -------------------------------------------------------------------------------------------
 * The table scrolls, the display under it stands still. The mapper counts lines and interrupts; the interrupt changes tile
 * banks, and at the last split also the place in the screen that is drawn from there on. */
void SetSplitHandler(u8 which) { ram[0x18] = E(0x943F + which); ram[0x19] = E(0x9440 + which); }                       /* E:9434 */
/* E:99EE. Lines between the splits, and the banks that begin there; depends on how far the camera is down. */
void SetSplits(void) {
  ram[0x474] = 0x0C; ram[0x470] = 0x84 - CameraY[0]; ram[0x473] = 0x10; ram[0x46F] = 0x47; ram[0x46D] = 0xFF; ram[0x46E] = 0x47; ram[0x472] = 0x14;
  u8 d = 0x6C - CameraY[0];
  if (!d) return;
  if (d < 0x31) { ram[0x46E] = 0x31 - d; ram[0x472] = 0x80; }
  else { ram[0x46F] = 0x79 - d; ram[0x473] = 0x80; }
}
/* 0:A888. The interrupt works on a copy. */
void CopySplits(void) { ram[0x4E] = 3; for (int i = 0; i < 4; i++) { ram[0x475 + i] = ram[0x46D + i]; ram[0x479 + i] = ram[0x471 + i]; } }
static void CountLines(u8 n) { hw_write(MMC3_IRQLATCH, n); hw_write(MMC3_IRQRELOAD, 1); hw_write(MMC3_IRQON, 1); }
/* 1:C981 */
void PlayPicture(void) {
  ShowPicture();
  hw_read(PPUSTATUS); hw_write(PPUSCROLL, ScrollX); hw_write(PPUSCROLL, ScrollY + 0x80);
  SetBgBanks(8);
  CopySplits();
}
/* 1:C96A */
void StartSplits(void) { ram[0x18] = 0x90; ram[0x19] = 0xFF; CountLines(ram[0x470]); hw_irq_on(); PlayPicture(); }

/* E:9934. The display is sent in halves: which 7 tiles, and where to. */
void PickTextHalf(void) {
  int i = FrameCount & 3;
  ram[0x4A] = E(0x9952 + i);
  if (GameState == 0x52 || GameState == 0x48) i += 4;
  ram[0x4B] = E(0x9956 + i);
}
/* F:E474. Seven letters of the message line */
void SendText(void) { PpuAt((u16)(0x2A00 | ram[0x79])); for (int i = 0; i < 7; i++) PpuPut(ram[0x62C + ram[0x7A] + i]); }
/* F:FCEE */
void SendDial(void) { SetSpriteBanks(0x40); PpuAt((u16)(ram[0x72] << 8 | ram[0x86])); for (int i = 0; i < 64; i++) PpuPut(PlungerDial[i]); }

/* E:8704. What the last frame has prepared goes to the picture unit, before play goes on. */
void SendTransfer(void) {
  if (ram[0xBC] == 0x12 || ram[0xBC] == 0x14) {                /* E:866E: eight single tiles */
    for (int i = 0; i < 8; i++) { PpuAt((u16)(ram[0x7B5 + i] << 8 | ram[0x7AD + i])); PpuPut(ram[0x7A5 + i]); }
  } else if (!ram[0xF1]) {                                     /* a moving part of the table's picture: one tile is read ... */
    SetBgBanksNow(ram[0xF3]);
    PpuAt((u16)(ram[0xBE] << 8 | ram[0xBD])); hw_read(PPUDATA);
    for (int i = 0; i < 16; i++) ram[0x782 + i] = hw_read(PPUDATA);
  } else {                                                     /* ... and written in the next frame */
    PpuAt((u16)(ram[0xC0] << 8 | ram[0xBF]));
    for (int i = 0; i < 16; i++) PpuPut(ram[0x782 + i]);
  }
  PpuAt((u16)(0x2B00 | ram[0x4B])); for (int i = 0; i < 7; i++) PpuPut(TextTiles[ram[0x4A] + i]);
  PpuAt(0x2BEB); PpuPut(ram[0x6EF]); PpuPut(ram[0x6F0]);
  PpuAt(0x2BF3); PpuPut(ram[0x6F1]); PpuPut(ram[0x6F2]); hw_read(PPUDATA); PpuPut(ram[0xA8]);
  if (!GameState) {
    PpuAt(0x3F0D); for (int i = 0; i < 3; i++) PpuPut(ram[0x39C + i]);
    PpuAt(0x3F05); PpuPut(PoliceColour); PpuAt(0x3F09); PpuPut(PoliceColour);
  } else SendColours();
  if (GameState != 4) { SendDial(); if (FrameCount & 2) SendText(); }
  StartSplits();
}
void PlayNmi(void) { SendTransfer(); PlayFrame(); }

/* F:FF82. The interrupt goes through ($18). */
static void SplitIrq(void) {                                   /* F:FF90 */
  int i = ram[0x4E]--;
  hw_write(MMC3_IRQLATCH, ram[0x474 + i]);
  u8 bank = ram[0x479 + i];
  if (bank & 0x80) { hw_write(MMC3_IRQLATCH, 1); ram[0x18] = 0xE1; ram[0x19] = 0xFA; }     /* the last split needs the exact line: one more interrupt */
  else SetBgBanksNow(bank);
}
static void DisplayIrq(void) {                                 /* F:FAE1: the display under the table */
  Delay(0x0B, 1); hw_spend(16);
  PpuAt(0x2000); SetBgBanksNow(0x10);
  Delay(4, 1); hw_spend(18);                                   /* the new place must come after the end of a line, and before the next */
  hw_read(PPUSTATUS); PpuAt(0x2A40); hw_write(PPUSCROLL, ScrollXBefore);
  hw_write(MMC3_IRQOFF, 0); hw_write(MMC3_IRQON, 0);
  CountLines(0x11);
  ram[0x4E] = 1; ram[0x47A] = 0x14;
  SetSplitHandler(0);
}
void Irq(void) {
  hw_write(MMC3_IRQOFF, 0); hw_write(MMC3_IRQON, 0);
  switch (ram[0x18] | ram[0x19] << 8) {
    case 0xFF90: SplitIrq(); break;
    case 0xFAE1: DisplayIrq(); break;
    case 0xE2AD: ram[0x45]++; hw_write(MMC3_IRQLATCH, 0xFF); break;                      /* F:E2AD: the title's wave waits for it */
    case 0x905E: hw_write(MMC3_SELECT, 0xC4); hw_write(MMC3_DATA, 0x16); hw_write(MMC3_SELECT, 0xC5); hw_write(MMC3_DATA, 0x17); break;   /* E:905E */
    case 0x8FF0: hw_spend(20); SetBgBanks(4); break;                         /* E:8FF0 */
  }
}

/* F:FC5F. Bends the title: scroll and screen are changed in each of 128 - from lines. */
void WavySplits(int from) {
  for (int i = from; i < 128; i++) {
    hw_read(PPUSTATUS); hw_spend(18);
    hw_write(PPUSCROLL, (ram[0x780 + i] & 7) | (ram[0x781 + i] & 0xF8)); hw_spend(4);
    hw_write(PPUCTRL, ram[0x700 + i]); hw_spend(i & 7 ? 80 : 79);     /* a line: 113 and two thirds */
  }
  hw_read(PPUSTATUS); hw_write(PPUCTRL, 0x88); hw_write(PPUSCROLL, 0);
  if (GameState != 0x16) return;
  int i = FrameCount >> 2 & 7;
  ram[0x39D] = F(0xFCBE + i); ram[0x39C] = F(0xFCC6 + i);
}
/* F:FABA. The 8 KiB of tiles in memory, in fact four times */
void ClearTiles(void) {
  for (int a = 0; a < 0x20; a += 4) {
    SetBgBanks((u8)(0x40 + a));
    hw_read(PPUSTATUS); PpuAt(0);
    for (int i = 0; i < 4096; i++) PpuPut(0);
  }
}
/* F:F9B2. All of the game's memory but the page of the stack, the sprites and the high scores */
void ClearGameMemory(void) {
  for (int i = 0x382; i < 0x800; i++) ram[i] = 0;
  for (int i = 0x24; i < 256; i++) ram[i] = 0;
}
/* F:F97B. A button counts from the normal controller or from the Famicom's expansion port. */
void ReadPads(void) {
  u8 a = 0, b = 0;
  hw_write(JOY1, 1); hw_write(JOY1, 0);
  for (int i = 0; i < 8; i++) { a = a << 1 | ((hw_read(JOY1) & 3) != 0); b = b << 1 | ((hw_read(JOY2) & 3) != 0); }
  PadPressed = (a ^ PadHeld) & a; PadHeld = a;
  Pad2Pressed = (b ^ Pad2Held) & b; Pad2Held = b;
}
