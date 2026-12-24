/* The display under the table. It is 7 tiles wide; TextTiles holds four rows of it. A big letter is two rows high: its two
 * tiles are in the table at 4:B5B0. */
#include "game.h"

static u8 T(int a) { return rom8(4, a); }
enum { ROW = 7, BIG = 0x45 /* the second set of letters: thin -> bright */ };
static u8 Upper(u8 letter, u8 set) { u8 t = T(0xB5B0 + (u8)(letter * 2)); return t ? t + set : 0; }
static u8 Lower(u8 letter, u8 set) { u8 t = T(0xB5B1 + (u8)(letter * 2)); return t ? t + set : 0; }

static void ClearRows(int n) { for (int i = 0; i < n * ROW; i++) TextTiles[i] = 0; }

/* ---- numbers ---------------------------------------------------------------------------------------------------------- */
static u8 numberSeen;                                          /* a digit that is not 0 has come: from here on zeros count. Only used within one number */
static void PutDigit(u8 *at, u8 digit, bool last, u8 set) {    /* 4:B646 */
  digit &= 15;
  if (!digit && !numberSeen && !last) { at[0] = at[ROW] = 0; return; }
  if (digit) numberSeen++;
  at[0] = T(0xB5B0 + digit * 2) + set; at[ROW] = T(0xB5B1 + digit * 2) + set;
}
static void PutTwoDigits(u8 *at, u8 value, bool last, u8 set) { u8 d = T(0xB6B9 + value); PutDigit(at, d >> 4, last, set); PutDigit(at + 1, d, last, set); ram[0x2C]++; /* a shot of the gallery depends on that, see HitFigure */ }
/* A number of seven digits, from four bytes of 0-99. */
static void PutNumber(u8 *at, const u8 *n, u8 set) {
  u8 d = T(0xB6B9 + n[0]);
  numberSeen = d & 0xF0;
  PutDigit(at, d, false, set); ram[0x2C]++;
  for (int i = 1; i < 4; i++) PutTwoDigits(&at[i * 2 - 1], n[i], i == 3, set);
}
static void PutScore(u8 set) { u8 at = T(0xB6B5 + Player); ram[0x2C] = at; PutNumber(TextTiles, &Scores[at], set); }                                       /* 4:B601 */
static void PutJackpot(int row) { ram[0x2C] = 0; PutNumber(&TextTiles[row * ROW], Jackpot, 0); }                                                              /* 4:ADA8 */

/* ---- the targets of the bonus stages, shown under the score ------------------------------------------------------------- */
static void PutStage(int upper, int lower, u8 *a, u8 *b) { for (int i = 5; i >= 0; i--) { a[i] = T(upper + i); b[i] = T(lower + i); } }
/* a bar that is `length` / 16 tiles long and trembles */
static void PutBar(u8 *row, int which, u8 tile) {              /* 4:BB0D */
  u8 n = (u8)((NextRandom() & T(0xBB4D + which)) + ram[0x34]);
  n = n < 0x10 ? 0 : n - 0x10;
  for (int i = 6; i >= 0; i--) {
    if (n < 0x10) { row[i] = T(0xBB49 + (n >> 2)); while (--i >= 0) row[i] = 0; return; }
    n -= 0x10; row[i] = tile;
  }
}
/* 4:B81E */
static void PutSecondStage(u8 *mid, u8 *low) {
  u8 v = BonusTargets;
  if (!JailDoor && BonusStage && (v & 0x0C) == 0x0C) {
    if (ram[0x67D] == 0x1F) v = (v & 0xF3) | (ram[0x675] >> 3 & 0x0C);
    else if (!(FrameCount & 0x20)) { PutStage(0xB891, 0xB898, mid, low); return; }
  }
  for (int i = 0, y = v << 1 & 0x18; i < 6; i++, y++) {
    low[i] = T(0xB917 + y);
    u8 c = T(0xB8F7 + y);
    if (c) mid[i] = mid[i] ? (y & 1) + 4 : c;
  }
}
static void PutTargets(void) {                                 /* 4:B77B */
  u8 blink = T(0xBADA + (FrameCount >> 2 & 7)), t = BonusTargets, *top = &ram[0x633], *mid = &ram[0x61E], *low = &ram[0x625];
  if (ram[0xFB]) {
    ram[0x34] = ram[0xFB] & 0x80 ? -ram[0xFB] : ram[0xFB];
    ram[0x39C] = 6; ram[0x39E] = 0x28;
    PutBar(top, 0, blink); PutBar(mid, 1, blink); PutBar(low, 2, blink);
    return;
  }
  if (t & 0x80) {                                              /* a stage is won: a pattern runs through */
    ram[0x39C] = 6; ram[0x39E] = 0x28;
    int y = (FrameCount >> 1 & 0x1E) | T(0xBA06 + (t >> 4));
    u8 a = T(0xBA0E + y), b = T(0xBA0F + y);
    for (int i = 0; i < 7; i++, a >>= 1, b >>= 1) {
      int k = (a & 1) + (b & 1) * 2;
      top[i] = T(0xBACE + k); mid[i] = T(0xBAD2 + k); low[i] = T(0xBAD6 + k);
    }
    return;
  }
  top[6] = T(0xB89F + (t >> 4)); mid[6] = T(0xB8A7 + (t >> 4)); low[6] = T(0xB8AF + (t >> 4));
  if (Saves & 0x30) {
    u8 n = Saves & 0x30;
    if (n == 0x30) top[6] = blink;
    if (n != 0x10) mid[6] = blink;
    low[6] = blink;
  }
  /* bits 0-1: the first stage, bits 2-3: the second. While its door is open the picture moves with the object or blinks. */
  u8 v = t; bool ready = false;
  if (!JailDoor && !BonusStage && (v & 3) == 3) {
    if (ram[0x67D] == 0x1C) { u8 k = (u8)(0xC5 - ram[0x679]) >> 3; v = (v & 0xFC) | (k < 4 ? k : 0); }
    else if (FrameCount & 0x20) v = (v & 0xFC) | 3;
    else ready = true;
  }
  if (!ready) PutStage(0xB8B7 + (v << 3 & 0x18), 0xB8D7 + (v << 3 & 0x18), top, mid);
  PutSecondStage(mid, low);
  if (ready) PutStage(0xB891, 0xB898, top, mid);
}

/* 4:ADC1. Score and targets; the score blinks while it is not saved yet or somebody speaks. */
static void ShowScore(void) {
  ClearRows(2);
  PutScore(0);
  PutTargets();
  if (!(ScoreDirty & 1) && SpeechWanted & 0x80 && !(FrameCount & 0x10)) ClearRows(2);
}

/* ---- messages: two lines of 7 big letters that roll in, stand for a while, and roll out ----------------------------------- */
static void PutText(u8 text, u8 set, u8 shift) {               /* 4:B3AB */
  u16 from = (u16)(rom16(4, 0xB3F9 + text) + shift);
  for (int i = 0; i < 14; i++) {
    u8 letter = mem(4, from + i), *at = &TextTiles[i < 7 ? i : i + 7];
    at[0] = Upper(letter, set); at[ROW] = Lower(letter, set);
  }
}
static void PutTextRolling(u8 text, u8 set) { PutText(text, set, MessageAnim[0] & 0x80 ? 0 : MessageAnim[0]); }      /* 4:B3A5 */
static void ShowText(u8 text) {                                /* 4:B29A */
  switch (MessageAnim[1]) {
    case 0:                                                    /* rolls in, a step every other frame */
      if (!(FrameCount & 1)) {
        MessageAnim[0] = T(0xB599 + MessageAnim[0]);
        if (!MessageAnim[0]) { MessageAnim[1]++; MessageTimer = Message == 0x0E || Message == 0x24 ? 150 : 90; }
      }
      PutTextRolling(text, BIG);
      break;
    case 1:                                                    /* stands */
      if (MessageTimer < 0x40) {
        u8 how = T(0xB2F2 + Message);
        if (how) { MessageAnim[1] += how & 0x80 ? 2 : 1; MessageTimer = 0x3F; }
      }
      PutText(text, BIG, 0);
      break;
    case 2: {                                                  /* blinks, faster and faster */
      u8 t = MessageTimer >> 3;
      if (t < 8 && !(FrameCount & T(0xB2CE + t))) ClearRows(6); else PutText(text, BIG, 0);
      break;
    }
    case 3:                                                    /* rolls out */
      if (!(FrameCount & 1)) { PutTextRolling(text, BIG); break; }
      MessageAnim[0] = T(0xB5A8 + MessageAnim[0]);
      PutTextRolling(text, BIG);
      if (MessageAnim[0] == 7) { MessageTimer = 90; Message = 0x15; MessageAnim[0] = 0; MessageAnim[1] = 1; }
      break;
  }
}
/* 4:B213. A text that blinks, with a beep */
static void AlarmText(u8 text) {
  if (!(FrameCount & 15)) SoundCh3 = SoundCh1 = 0x44;
  if (FrameCount & 8) ShowText(text); else ClearRows(4);
}
/* 4:AFF7. The text is copied into memory at $0450, and a number of three letters is put into its second line. */
static void ShowTextWithNumber(u8 text, u8 number) {
  for (int i = 0; i < 14; i++) ram[0x450 + i] = T(0xB006 + text + i);
  for (int i = 0; i < 3; i++) ram[0x457 + i] = T(0xB357 + (u8)(number + i));
  ShowText(0x0A);
}
static u8 SpeedNumber(void) { return (u8)(ram[0xBB] * 3); }     /* + a carry that is never set: $BB is small */

/* 4:B134. The jackpot runs through all signs: two bits per letter pick lit, half or dark. */
static void ShowJackpotWave(void) {
  PutJackpot(0);
  u8 *r0 = TextTiles, *r1 = r0 + 7, *r2 = r0 + 14, *r3 = r0 + 21;
  u8 x = (u8)(-MessageTimer << 2);
  u8 m[4]; for (int i = 3; i >= 0; i--) m[i] = T(0xB034 + (u8)(x + 3 - i));        /* 2C-2F */
#define LIT(row, k) (m[k] & 0x80 && (row)[i] ? (u8)((row)[i] + BIG) : 0)
  for (int i = 0; i < 7; i++) {
    r2[i] = LIT(r0, 2); r3[i] = LIT(r1, 0); r0[i] = LIT(r0, 3); r1[i] = LIT(r1, 1);
    for (int k = 0; k < 4; k++) m[k] <<= 1;
  }
}

/* 4:AF34. In the bonus stages: hits or energy, and the time left */
static void ShowStageStatus(void) {
  ClearRows(4);
  u8 *r0 = TextTiles, life = ram[0x7AF], time = ram[0x7B0];
  if (!(ram[0x7B2] & 0x80) && ram[0x7B2] >= 4) PutScore(BIG);
  else if (ram[0x6AD] == 0) {                                  /* a bar in two rows, four steps in each tile */
    int y = 1;
    for (int n = life >> 3; n; n--) { r0[y++] = 0x7C; if (y == 6) y += 2; }
    if (life >> 1 & 3) r0[y] = T(0xAFF3 + (life >> 1 & 3));
  } else if (!(ram[0x6AD] & 0x80)) return;
  else if (ram[0x7B2] & 0x80 || (ram[0x7B2] == 0 && ScrollX != 0x38)) for (int i = 0; i < 5; i++) ram[0x62D + i] = 0;
  else {
    if (ram[0x7B2] == 0) for (int i = 0x50; i >= 0; i -= 4) OamPage[i] = 0xF8;
    u8 pic = ram[0x3D8] ? ram[0x3D8] : (FrameCount >> 3 & 7) + 4;
    u8 y = T(0xB937 + pic);
    for (int i = 0; i < 7; i++) { r0[i] = T(0xB943 + (u8)(y + i)); r0[7 + i] = T(0xB94A + (u8)(y + i)); }
  }
  /* 4:AFCE: the clock; the last ten seconds blink */
  if (time && ram[0x7B2] & 0x80 && time < 10 && FrameCount & 0x10) return;
  numberSeen = 0;
  PutTwoDigits(&ram[0x610 + 0x11], time, true, BIG);
}

/* 2:A054. The line of small letters above the display: which 14 letters, and which half is sent in this frame */
void PickMessageText(void) {
  int half = FrameCount & 1;
  ram[0x7A] = half ? 7 : 0;
  hw_spend((half ? 11 : 10) + (GameState == 0x52 ? 15 : GameState == 0x48 ? 18 : 15));           /* the times: without the return, it is called from another bank */
  if (GameState == 0x52 || GameState == 0x48) half += 2;
  ram[0x79] = rom8(2, 0xA0B5 + half);
  u8 m = Message;
  if (m >= 0x0F && m < 0x15) {                                 /* these take turns */
    u8 k = m < 0x11 ? 0 : rom8(2, 0xA0B9 + (FrameCount >> 3 & 7));
    hw_spend(m < 0x11 ? 14 + 14 + 25 : k ? 14 + 17 + 17 : 14 + 17 + 35);
    m = k ? k : (FrameCount >> 4 & 1) + 0x0F;
    Message = m; ram[0xCD] = m;
  } else hw_spend(m < 0x0F ? 15 : 14 + 18);
  u16 from = (u16)(rom8(2, 0xA0C1 + m) | rom8(2, 0xA0E8 + m) << 8);
  hw_spend(22 + Cross(0xA0C1, m) + Cross(0xA0E8, m) + 209);    /* 14 turns of 15 */
  for (int i = 13; i >= 0; i--) { ram[0x62C + i] = mem(2, from + i); hw_spend(Cross(from, (u8)i)); }
}

/* 4:ADF4. The display is redrawn in every frame. */
void DrawDisplay(void) {
  ram[0xA8] = 0x55;
  int on;                                                      /* the lamp of the ball saver */
  if (HeldBall & 0x80) on = (Saves & 8) != 0;
  else {
    u8 t = PathTimer[HeldBall] >> 4;
    ram[0x603] = t;                                            /* probably a slip in the original: these are the last two digits of player 1's score */
    on = !(FrameCount & T(0xADE4 + t));
  }
  for (int i = 0; i < 4; i++) ram[0x6EF + i] = T(0xB9B3 + i * 2 + on);
  if (Message != ram[0xCD]) { ram[0xCD] = Message; ram[0xCE] = 6; }
  u8 k;                                                        /* colours; bit 7: the third one pulses */
  if (ram[0xCE]) { ram[0xCE]--; k = 8; } else k = T(0xAEE7 + Message);
  ram[0x39C] = T(0xAF0E + (k & 0x7F));
  u8 c = T(0xAF0F + (k & 0x7F));
  if (k & 0x80) {
    c &= 15;
    if (Message == 0x22 || Message == 0x16 || Message == 0x17) { ram[0xA8] = 0x57; c = T(0xAF2C + (FrameCount >> 4 & 7)); }
    c |= T(0xAF24 + (FrameCount >> 2 & 7));
  }
  ram[0x39E] = c;

  switch (Message) {
    case 0: case 1: case 2: case 3: ShowScore(); break;        /* one for each player */
    case 0x04: ShowText(0x08); break;
    case 0x05: ShowTextWithNumber(0x0E, SpeedNumber()); break;
    case 0x06: ShowText(0x04); break;
    case 0x07: ShowText(0x06); break;
    case 0x08: case 0x0D:
      if (Message == 0x0D) ram[0xA8] = 0x57;
      { u8 text = Message == 0x0D ? 0x1E : 0x1A; if (MessageTimer < 0x1E) { MessageTimer = 0x5A; Message = 9; } ShowText(text); }
      break;
    case 0x09: ClearRows(4); PutJackpot(2); break;
    case 0x0A: ShowText(0x00); break;
    case 0x0B: ShowTextWithNumber(0x1C, (u8)(ExtraBallLights * 3 + 0x18)); break;
    case 0x0C: AlarmText(0x02); break;
    case 0x0E: ShowText(0x18); break;
    case 0x0F: ShowText(0x14); break;
    case 0x10: ShowText(0x16); break;
    case 0x11: case 0x12: case 0x13: case 0x14: ShowText((u8)(Message * 2 - 0x16)); break;
    case 0x15: ShowTextWithNumber(0x00, SpeedNumber()); break;
    case 0x16:
      if (MessageTimer < 8) { Message = 0x17; MessageTimer = 0xFF; }
      ShowText(0x1C); break;
    case 0x17: ShowJackpotWave(); break;
    case 0x18: case 0x19: case 0x1A: case 0x1B: ClearRows(2); PutScore(0); PutJackpot(2); break;
    case 0x1C: case 0x1D: case 0x1E: case 0x1F: ShowStageStatus(); break;
    case 0x20: if (MessageTimer < 0x2D) Message = ram[0xCD] = 0x21; AlarmText(0x20); break;
    case 0x21: ram[0xA8] = 0x57; AlarmText(0x22); break;
    case 0x22: AlarmText(0x24); break;
    case 0x23: AlarmText(0x26); break;
    case 0x24: ShowText(0x28); break;
    case 0x25: if (MessageTimer < 0x1E) { Message = ram[0xCD] = 0x26; MessageTimer = 0x3C; } AlarmText(0x2A); break;
    case 0x26: ram[0xA8] = 0x57; AlarmText(0x2C); break;
  }
}
