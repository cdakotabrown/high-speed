/* Music, sound effects and speech. Four channels, numbered 0, 4, 8, 12 like the registers they belong to. Each has a melody and,
 * in front of it, an effect; both are lists of bytes in bank 6/7. Speech goes to the output level directly, sample by sample. */
#include "game.h"

/* per channel, 16 bytes apart in groups of four */
#define TuneOn    ram[0x481 + c]
#define NoteLeft  ram[0x482 + c]
#define TunePtr   (0x483 + c)
#define EffectOn  ram[0x491 + c]
#define EffectLeft ram[0x492 + c]
#define EffectPtr (0x493 + c)
#define Duty      ram[0x4A1 + c]
#define Sweep     ram[0x4A2 + c]
#define PitchLo   ram[0x4A3 + c]
#define PitchHi   ram[0x4A4 + c]
#define FxVolume  ram[0x4B1 + c]
#define FxSweep   ram[0x4B2 + c]
#define FxPitchLo ram[0x4B3 + c]
#define FxPitchHi ram[0x4B4 + c]
#define ReturnPtr (0x4C1 + c)
#define Repeats   ram[0x4C3 + c]
#define VibStep   ram[0x4C4 + c]
#define FixedLength ram[0x4D1 + c]
#define Volume    ram[0x4D2 + c]
#define SwellWait ram[0x4D3 + c]
#define Transpose ram[0x4D4 + c]
#define VibWidth  ram[0x4E1 + c]
#define VibLeft   ram[0x4E2 + c]
#define VibSpeed  ram[0x4E3 + c]
#define VibClock  ram[0x4E4 + c]
#define StartVolume ram[0x4F1 + c]                      /* bit 7: each note starts with it */
#define SwellClock ram[0x4F3 + c]
#define SlideClock ram[0x4F4 + c]
#define SlideSteps ram[0x501 + c]
#define SlideWait ram[0x502 + c]
#define SlideStep ram[0x503 + c]
#define SlideFlips ram[0x504 + c]
#define SwellTo   ram[0x511 + c]                        /* swell: where to; tremolo: the step */
#define SwellHold ram[0x512 + c]
#define SwellKind ram[0x513 + c]                        /* 0 none, 1 swell, 2 tremolo */
#define SwellSpeed ram[0x514 + c]
#define SlideSpeed ram[0x521 + c]
#define Beat      ram[0x24]
#define Tempo     ram[0x25]

/* Effect $1C is played by the game, but its list begins at $0066: the game's own memory. Its sound is whatever lies there. */
static u8 S(u16 a) { return mem(6, a); }
static u16 Ptr(int at) { return (u16)(ram[at] | ram[at + 1] << 8); }
static void SetPtr(int at, u16 p) { ram[at] = (u8)p; ram[at + 1] = (u8)(p >> 8); }
static void Reg(int c, int r, u8 v) { hw_spend(1); hw_write((u16)(0x4000 + c + r), v); }   /* sta $4000,x: a cycle more than a plain store */

/* Time. The player runs in the blank interrupt, also while a screen is being loaded: how long it takes decides how far the loading
 * gets in a frame. So each step spends the cycles of the original's instructions for the way it takes (tools/cyc.py lists them). */
static u16 Base;                                        /* the original reads a list through a pointer and Y; a read that leaves the pointer's page takes a cycle more */
static u8 Y(u16 p) { hw_spend(Cross(Base, (u8)(p - Base))); return S(p); }
static u16 Y16(u16 p) { u8 lo = Y(p); return (u16)(lo | Y(p + 1) << 8); }

static void SendNote(int c, u8 hiBefore) {                     /* 6:ACCD. The high byte only when it changed: it restarts the wave */
  hw_spend(10); Reg(c, 0, (Duty & 0xE0) | Volume); hw_spend(4); Reg(c, 2, PitchLo); hw_spend(7);
  if (PitchHi != hiBefore) { hw_spend(2); Reg(c, 3, PitchHi); hw_spend(6); } else hw_spend(9);
}
static void NewNote(int c) { hw_spend(9); Reg(c, 1, Sweep); SendNote(c, 0xFF); }                        /* 6:ACC3 */
static void SetVolume(int c, u8 v) { Volume = v; if (StartVolume & 0x80) { StartVolume = v | 0x80; hw_spend(28); } else hw_spend(18); }   /* 6:AE43 */

/* 6:ADB7. The commands below $19. p points at the command; gives the place to go on; *effect: go on as an effect.
 * The time of each is its own instructions and the two cycles to the next byte of the tune. */
enum { STOP = 0 };
static u16 Command(int c, u16 p, bool *effect) {
  u8 cmd = S(p++), v;
  *effect = false;
  hw_spend(29);                                                /* the jump through the table at 6:ADCA */
  switch (cmd) {
    case 0x00: TuneOn = 0; hw_spend(12); Reg(c, 0, 0x10); hw_spend(6); return STOP;
    case 0x01: p = Y16(p); Base = p; hw_spend(33); return p;                        /* go to */
    case 0x02: EffectOn &= 0xFE; *effect = true; hw_spend(16); return p;
    case 0x03: v = Y(p); Duty = v; hw_spend(49); SetVolume(c, v & 0x1F); Sweep = Y(p + 1); PitchHi = Y(p + 2); return p + 3;
    case 0x04: Repeats = Y(p); SetPtr(ReturnPtr, p + 1); p = Y16(p + 1); Base = p; hw_spend(67); return p;            /* play a part n times */
    case 0x05: p = Base = Ptr(ReturnPtr);                                               /* its end */
      if (--Repeats) { p = Y16(p); Base = p; hw_spend(59); return p; }
      hw_spend(29); return p + 2;
    case 0x06: FixedLength = Y(p); hw_spend(17); return p + 1;
    case 0x07: FixedLength = 0; hw_spend(12); return p;
    case 0x08: case 0x17:                                      /* vibrato */
      v = Y(p); VibWidth = v; VibLeft = v >> 1; VibSpeed = VibClock = Y(p + 1) + 1; VibStep = -Y(p + 2);
      if (cmd == 0x08) { hw_spend(75); return p + 3; }
      VibClock = Y(p + 3); hw_spend(87); return p + 4;
    case 0x09: VibWidth = 0; hw_spend(12); return p;
    case 0x0A: case 0x0B:                                      /* slide up, down */
      SlideWait = Y(p); SlideSpeed = SlideClock = Y(p + 1) + 1; SlideSteps = Y(p + 2);
      v = Y(p + 3); SlideStep = cmd == 0x0A ? -v : v; SlideFlips = Y(p + 4); hw_spend(cmd == 0x0A ? 92 : 89); return p + 5;
    case 0x0C: SwellKind = 0; hw_spend(27); SetVolume(c, Y(p) | 0x10); return p + 1;
    case 0x0D: case 0x16:                                      /* each note swells to a volume */
      if (cmd == 0x16) { StartVolume = Volume | 0x80; hw_spend(11); }
      SwellKind = 1; SwellWait = SwellHold = Y(p) + 1; SwellSpeed = SwellClock = Y(p + 1) + 1; SwellTo = Y(p + 2) | 0x10;
      hw_spend(83); SetVolume(c, Volume | 0x10); return p + 3;
    case 0x0E:                                                 /* tremolo */
      v = Y(p); SwellKind = 2; SwellWait = v; SwellHold = v >> 1; SwellSpeed = SwellClock = Y(p + 1) + 1; SwellTo = Y(p + 2);
      hw_spend(82); SetVolume(c, Volume | 0x10); return p + 3;
    case 0x0F: SwellKind = 0; hw_spend(12); return p;
    case 0x10: Tempo = Y(p); hw_spend(19); return p + 1;
    case 0x11: Tempo += Y(p); hw_spend(23); return p + 1;
    case 0x12: Transpose = Y(p); hw_spend(21); return p + 1;
    case 0x13: Transpose += Y(p); hw_spend(26); return p + 1;
    case 0x14: v = Y(p); for (int i = 0; i < 16; i += 4) ram[0x4D4 + i] = v; hw_spend(28); return p + 1;         /* all four */
    case 0x15: StartVolume = 0; hw_spend(12); return p;
    case 0x18: PoliceFlash = 100; hw_spend(11); return p;      /* the blue light on the table */
    default: return STOP;
  }
}
static void PlayTune(int c, u16 p);
static void PlayEffect(int c, u16 p) {                         /* 6:AD51 */
  u8 v = Y(p);
  if (!v) { EffectOn = 0; if (TuneOn) { hw_spend(22); NewNote(c); } else { hw_spend(20); Reg(c, 0, 0x10); hw_spend(6); } return; }
  if (v < 0x10) { bool effect; hw_spend(13); p = Command(c, p, &effect); if (p) { if (effect) PlayEffect(c, p); else PlayTune(c, p); } return; }
  FxVolume = (FxVolume & 0xF0) | v >> 4;
  hw_spend(37); Reg(c, 0, FxVolume); hw_spend(4); Reg(c, 1, FxSweep);
  bool other = (FxPitchHi ^ Y(p)) & 7;
  hw_spend(other ? 21 : 22);
  if (other) { FxPitchHi = (FxPitchHi & 0xF8) | (v & 7); hw_spend(14); Reg(c, 3, FxPitchHi); }
  FxPitchLo = Y(p + 1); hw_spend(12); Reg(c, 2, FxPitchLo);
  SetPtr(EffectPtr, p + 2); hw_spend(28);
}
static void PlayTune(int c, u16 p) {                           /* 6:AB56 */
  u8 n;
  for (;;) {
    n = Y(p);
    if (n & 0x80) break;
    bool effect; hw_spend(10); p = Command(c, p, &effect); if (!p) return; if (effect) { PlayEffect(c, p); return; }
  }
  hw_spend(n != 0x80 ? 18 : 13);
  if (n != 0x80) n += Transpose;
  u8 at = (u8)(n << 1);
  VibLeft = (VibWidth >> 1) + (VibWidth & 1);
  PitchLo = c != 12 ? S(0xAFCA + at) : at ? (u8)(at - 0x82) >> 1 : 0;
  PitchHi = (PitchHi & 0xF8) | (c != 12 ? S(0xAFCB + at) : 0);
  hw_spend(28 + Cross(0xAFCA, at) + (c != 12 ? 1 + 19 + Cross(0xAFCB, at) : (at ? 8 : 5) + 16));
  if (!EffectOn) { hw_spend(17); NewNote(c); } else hw_spend(12);
  if (FixedLength) { NoteLeft = FixedLength; hw_spend(10); } else { NoteLeft = Y(++p); hw_spend(16); }
  SetPtr(TunePtr, p + 1); hw_spend(35);
}
static void Bend(int c, u8 step) { u16 p = (u16)((PitchHi << 8 | PitchLo) + (s8)step); PitchLo = (u8)p; PitchHi = (u8)(p >> 8); }
static void ShapeNote(int c) {                                 /* 6:ABB6: the frames in which no beat falls */
  u8 hi = PitchHi; int t = 13;
  if (!SlideSpeed) t += 2;                                     /* these three branches lead into another page: a cycle more */
  else if (t += 6, !SlideWait ? (t += 1, true) : (t += 9, !--SlideWait) ? true : (t += 2, false)) {
    if (--SlideClock) t += 11;
    else {
      SlideClock = SlideSpeed; t += 9 + 18;
      if (!--SlideSteps) { SlideSpeed = 0; t += 7; } else t += 1;
      u8 step = SlideStep; t += 8;
      if (SlideFlips) { SlideFlips--; step = -step; t += 20; } else t += 5;
      t += (step & 0x80 ? 3 : 4) + 22;
      Bend(c, step);
    }
  }
  t += 6;
  if (!VibWidth) t += 1;
  else if (--VibClock) t += 10;
  else {
    VibClock = VibSpeed; t += 9 + 21;
    if (!((PitchHi & 7) | PitchLo)) t += 1;
    else {
      t += (VibStep & 0x80 ? 10 : 9) + 31;
      Bend(c, VibStep);
      if (!--VibLeft) { VibLeft = VibWidth; VibStep = -VibStep; t += 27; } else t += 1;
    }
  }
  t += 6;
  if (!SwellKind) t += 1;
  else if (SwellKind == 2 ? (t += 5, true) : SwellWait == 1 ? (t += 4 + 9, true) : (t += 4 + 8 + 9, !--SwellWait) ? true : (t += 1, false)) {
    if (--SwellClock) t += 10;
    else {
      SwellClock = SwellSpeed; t += 9 + 17;
      if (SwellKind == 1) {
        t += 1 + 10 + 12;
        if (Volume >= SwellTo) { Volume--; t += 1 + 7; } else { Volume++; t += 10; }
        if (!((Volume ^ SwellTo) & 15)) { SwellKind = 0; t += 5; } else t += 1;
      } else {
        u8 v = Volume + SwellTo; t += 17 + 9;
        if (v & 0x10) { Volume = v; t += 8; } else t += 1;
        if (!--SwellHold) { SwellHold = SwellWait; SwellTo = (u8)~(SwellTo - 1); t += 30; } else t += 1;
      }
    }
  }
  if (!EffectOn) { hw_spend(t + 7); SendNote(c, hi); } else hw_spend(t + 12);
}
static void StartEffect(int c, u8 n) {                         /* 6:ACF7 */
  u16 p = rom16(6, 0xB0F3 + (n & 0xFE));
  hw_spend(116 + Cross(0xB0F3, n & 0xFE) + Cross(0xB0F4, n & 0xFE)); Base = p;
  EffectOn = n; VibWidth = 0; ram[0x522 + c] = 0;
  u8 v = Y(p); Y(p); EffectLeft = v & 15; FxVolume = v & 0xF0; FxSweep = Y(p + 1); FxPitchHi = Y(p + 2);
  SetPtr(EffectPtr, p + 3);
}
/* 6:AAC9. Without its own jmp and rts: those are counted where it is called. */
void SoundTick(void) {
  hw_spend(SoundOn & 2 ? 8 : 26);
  for (int c = 0; c < 16; c += 4) if (!(SoundOn & 2)) ram[0x522 + c] = 0; else if (ram[0x522 + c]) { hw_spend(c == 12 ? 14 : 17); StartEffect(c, ram[0x522 + c]); } else hw_spend(7);
  bool beat = Beat + Tempo > 255; Beat += Tempo; hw_spend(18);
  for (int c = 0; c < 16; c += 4) {
    if (!TuneOn) hw_spend(7);
    else if (!beat) { hw_spend(20); ShapeNote(c); }
    else if (--NoteLeft) hw_spend(34);
    else {
      SlideSpeed = 0;
      if (StartVolume) { Volume = StartVolume & 0x7F; SwellKind = 1; SwellWait = SwellHold; hw_spend(22); }
      Base = Ptr(TunePtr); hw_spend(59); PlayTune(c, Base);
    }
    if (!EffectOn) hw_spend(7);
    else if (EffectLeft >= 16) { EffectLeft -= 16; hw_spend(33); }
    else { EffectLeft |= EffectLeft << 4; Base = Ptr(EffectPtr); hw_spend(59); PlayEffect(c, Base); }
    hw_spend(c < 12 ? 13 : 12);
  }
}
/* F:FF39 */
void SoundFrame(void) { hw_spend(SoundOn & 1 ? 16 : 17); hw_write(SND_CHN, SoundOn & 1 ? 0x0F : 0); Far(SoundTick()); }
/* 6:AA84 */
void StartTune(void) {
  hw_spend(345);
  u8 n = ram[0xE5], on = n;
  Beat = 0; Tempo = S(0xB048 + n);
  for (int c = 0, y = (u8)(n << 3); c < 16; c += 4, y += 2, on = (u8)y) {
    TuneOn = on; SetPtr(TunePtr, rom16(6, 0xB05B + y)); NoteLeft = 1;
    FixedLength = VibWidth = SlideSpeed = Transpose = 0;
  }
}
/* F:E12B. The interrupt stays off meanwhile, it would play half a tune. */
void PlayMusic(u8 n) {
  hw_spend(19); PpuCtrl &= 0x7F; hw_write(PPUCTRL, PpuCtrl);
  ram[0xE5] = MusicNow = n;
  hw_spend(13); Far(StartTune());
  hw_spend(8); PpuCtrl |= 0x80; hw_write(PPUCTRL, PpuCtrl); hw_spend(6);
}
/* F:E124 */
void ChangeMusic(void) { if (!(MusicWanted & 0x80)) PlayMusic(MusicWanted); }
bool MusicPlays(void) { return ram[0x481] | ram[0x485] | ram[0x489] | ram[0x48D]; }                                  /* 0:A668 */

/* 0:A603. Which music belongs to what happens now? */
void ChooseMusic(void) {
  u8 want; bool jackpot = Message == 0x16 || Message == 0x17;
  hw_spend(6 + (Message == 0x16 ? 8 : Message == 0x17 ? 11 : 12));
  if (jackpot && !EndOfBall) { want = 13; hw_spend(11); }
  else {
    if (jackpot) { MessageTimer = 1; hw_spend(13); }
    u8 way = ram[0xE2];
    if (way && !(way & 0x80)) { ram[0xE2] = 0xFF; want = way == 1 ? 12 : BonusStage < 2 ? 16 : 14; hw_spend(7 + (way == 1 ? 12 : BonusStage < 2 ? 21 : 25)); }   /* 1 a stage opens, 2 the ball is in */
    else {
      hw_spend(way ? 8 : 6);
      if (!(MusicWanted & 0x80)) { hw_spend(12); return; }
      want = rom8(0, 0xA675 + Phase);
      hw_spend(5 + 37);
      if (!MusicPlays()) { MusicWanted = want; hw_spend(12); return; }
      if (!rom8(0, 0xA656 + MusicNow)) { hw_spend(2 + 10 + 6); return; }                         /* this one is played to its end */
      hw_spend(2 + 9);
    }
  }
  if (want != MusicNow) { MusicWanted = want; hw_spend(14); } else hw_spend(12);
}

/* ---- speech -------------------------------------------------------------------------------------------------------------------
 * E:8AE4. 4 bits a sample, in banks 8-11, with one value put in between. The times are those of the original's loops. */
static u8 T(int a) { return rom8(14, a); }
static void Level(u8 v) { hw_write(0x4011, v); }
#define PairNow ram[0x2D]                               /* two samples. Never cleared: a text that begins with a pause slides from the last one of another text, a slip */
/* A write to the output level costs the console nothing: its four cycles are in the numbers here. */
static void Slide(u8 from, u8 to, int there, int down, int up) {                                    /* E:8B0F, E:8B68 */
  for (;;) { hw_spend(4); Level(from); if (from == to) { hw_spend(there - 4); return; } hw_spend((from > to ? down : up) - 4); from += from < to ? 1 : -1; }
}
static void Sample(u8 v) {                                     /* E:8BA8. The two loops, 5 cycles a turn, set the speed of a voice */
  u8 half = (u8)((v - ram[0x56B]) >> 1);
  ram[0x56C] = half;
  hw_spend(49); Level((u8)(v - half) >> 2);
  hw_spend(5 * (ram[0x40] ? ram[0x40] : 256) + 18); ram[0x56B] = v; Level(v >> 2);
  hw_spend(5 * (ram[0x41] ? ram[0x41] : 256) + 8);
}
void PlaySpeech(u8 state) {
  u8 was = GameState, what = SpeechWanted;
  GameState = state;                                           /* the interrupt keeps the picture and the music going */
  u16 words = (u16)(T(0x8C27 + what) | T(0x8C2C + what) << 8);
  ram[0x40] = T(0x8C31 + what); ram[0x41] = T(0x8C36 + what);
  hw_spend(state == 2 ? 53 : 56);
  for (u8 n = 0;; n++) {
    u8 w = romp(0, words + n);
    hw_spend(15 + Cross(words, n));
    if (w == 0x80) { hw_spend(8); break; }
    if (w & 0x80) { u8 until = FrameCount + (w & 0x7F); hw_spend(12); for (;;) { hw_waiting(); bool there = FrameCount == until; hw_spend(3); if (there) break; hw_spend(3); } hw_spend(5); }   /* cmp, bne */
    else {
      u8 hi = T(0x8C3C + 2 * w); int pair = hi & 0x80 ? 10 : 8; u16 p = (u16)(T(0x8C3B + 2 * w) | hi << 8 | 0x8000);
      hw_spend(30 + Cross(0x8C3B, (u8)(2 * w)) + Cross(0x8C3C, (u8)(2 * w)) + (hi & 0x80 ? 1 : 2)); DataBank();
      u8 lo = romp(pair, p), more = romp(pair, p + 1);
      hw_spend(35 + Cross(p, 1) + ((u8)p >= 0xFE ? 5 : 1)); p += 2;
      hw_spend(60); PairNow = romp(pair, p++);
      hw_spend(12); Slide(0x20, (PairNow & 0xF0) >> 1, 10, 16, 17);
      for (;;) {
        hw_spend(9); Sample(PairNow); hw_spend(79); Sample((u8)(PairNow << 4));
        if (--lo) hw_spend(8);
        else if (--more & 0x80) { hw_spend(17); break; }
        else hw_spend(15);
        hw_spend(60); PairNow = romp(pair, p++);
      }
    }
    hw_spend(11); Slide((PairNow & 15) << 2, 0x20, 9, 15, 16);
  }
  DataBank(); hw_spend(2);
  hw_write(SND_CHN, 0x0F);
  SpeechWanted = T(0x8BF0 + what); SpeechDelay = T(0x8BF5 + what);
  hw_spend(27); GameState = was;
}
