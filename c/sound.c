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
static u16 S16(u16 a) { return (u16)(S(a) | S(a + 1) << 8); }
static u16 Ptr(int at) { return (u16)(ram[at] | ram[at + 1] << 8); }
static void SetPtr(int at, u16 p) { ram[at] = (u8)p; ram[at + 1] = (u8)(p >> 8); }
static void Reg(int c, int r, u8 v) { hw_write((u16)(0x4000 + c + r), v); }

static void SendNote(int c, u8 hiBefore) {                     /* 6:ACCD. The high byte only when it changed: it restarts the wave */
  Reg(c, 0, (Duty & 0xE0) | Volume); Reg(c, 2, PitchLo);
  if (PitchHi != hiBefore) Reg(c, 3, PitchHi);
}
static void NewNote(int c) { Reg(c, 1, Sweep); SendNote(c, 0xFF); }                                                  /* 6:ACC3 */
static void SetVolume(int c, u8 v) { Volume = v; if (StartVolume & 0x80) StartVolume = v | 0x80; }                   /* 6:AE43 */

/* 6:ADB7. The commands below $10. p points at the command; gives the place to go on; *effect: go on as an effect */
enum { STOP = 0 };
static u16 Command(int c, u16 p, bool *effect) {
  u8 cmd = S(p++);
  *effect = false;
  switch (cmd) {
    case 0x00: TuneOn = 0; Reg(c, 0, 0x10); return STOP;
    case 0x01: return S16(p);                             /* go to */
    case 0x02: EffectOn &= 0xFE; *effect = true; return p;
    case 0x03: Duty = S(p); SetVolume(c, S(p) & 0x1F); Sweep = S(p + 1); PitchHi = S(p + 2); return p + 3;
    case 0x04: Repeats = S(p); SetPtr(ReturnPtr, p + 1); return S16(p + 1);            /* play a part n times */
    case 0x05: p = Ptr(ReturnPtr); return --Repeats ? S16(p) : p + 2;                  /* its end */
    case 0x06: FixedLength = S(p); return p + 1;
    case 0x07: FixedLength = 0; return p;
    case 0x08: case 0x17:                                      /* vibrato */
      VibWidth = S(p); VibLeft = S(p) >> 1; VibSpeed = VibClock = S(p + 1) + 1; VibStep = -S(p + 2);
      if (cmd == 0x08) return p + 3;
      VibClock = S(p + 3); return p + 4;
    case 0x09: VibWidth = 0; return p;
    case 0x0A: case 0x0B:                                      /* slide up, down */
      SlideWait = S(p); SlideSpeed = SlideClock = S(p + 1) + 1; SlideSteps = S(p + 2);
      SlideStep = cmd == 0x0A ? -S(p + 3) : S(p + 3); SlideFlips = S(p + 4); return p + 5;
    case 0x0C: SwellKind = 0; SetVolume(c, S(p) | 0x10); return p + 1;
    case 0x0D: case 0x16:                                      /* each note swells to a volume */
      if (cmd == 0x16) StartVolume = Volume | 0x80;
      SwellKind = 1; SwellWait = SwellHold = S(p) + 1; SwellSpeed = SwellClock = S(p + 1) + 1; SwellTo = S(p + 2) | 0x10;
      SetVolume(c, Volume | 0x10); return p + 3;
    case 0x0E:                                                 /* tremolo */
      SwellKind = 2; SwellWait = S(p); SwellHold = S(p) >> 1; SwellSpeed = SwellClock = S(p + 1) + 1; SwellTo = S(p + 2);
      SetVolume(c, Volume | 0x10); return p + 3;
    case 0x0F: SwellKind = 0; return p;
    case 0x10: Tempo = S(p); return p + 1;
    case 0x11: Tempo += S(p); return p + 1;
    case 0x12: Transpose = S(p); return p + 1;
    case 0x13: Transpose += S(p); return p + 1;
    case 0x14: for (int i = 0; i < 16; i += 4) ram[0x4D4 + i] = S(p); return p + 1;         /* all four */
    case 0x15: StartVolume = 0; return p;
    case 0x18: PoliceFlash = 100; return p;                    /* the blue light on the table */
    default: return STOP;
  }
}
static void PlayTune(int c, u16 p);
static void PlayEffect(int c, u16 p) {                         /* 6:AD51 */
  u8 v = S(p);
  if (!v) { EffectOn = 0; if (TuneOn) NewNote(c); else Reg(c, 0, 0x10); return; }
  if (v < 0x10) { bool effect; p = Command(c, p, &effect); if (p) { if (effect) PlayEffect(c, p); else PlayTune(c, p); } return; }
  FxVolume = (FxVolume & 0xF0) | v >> 4;
  Reg(c, 0, FxVolume); Reg(c, 1, FxSweep);
  if ((FxPitchHi ^ v) & 7) { FxPitchHi = (FxPitchHi & 0xF8) | (v & 7); Reg(c, 3, FxPitchHi); }
  FxPitchLo = S(p + 1); Reg(c, 2, FxPitchLo);
  SetPtr(EffectPtr, p + 2);
}
static void PlayTune(int c, u16 p) {                           /* 6:AB55 */
  u8 n;
  while (!((n = S(p)) & 0x80)) { bool effect; p = Command(c, p, &effect); if (!p) return; if (effect) { PlayEffect(c, p); return; } }
  if (n != 0x80) n += Transpose;
  u8 at = (u8)(n << 1);
  VibLeft = (VibWidth >> 1) + (VibWidth & 1);
  PitchLo = c != 12 ? S(0xAFCA + at) : at ? (u8)(at - 0x82) >> 1 : 0;
  PitchHi = (PitchHi & 0xF8) | (c != 12 ? S(0xAFCB + at) : 0);
  if (!EffectOn) NewNote(c);
  NoteLeft = FixedLength ? FixedLength : S(++p);
  SetPtr(TunePtr, p + 1);
}
static void Bend(int c, u8 step) { u16 p = (u16)((PitchHi << 8 | PitchLo) + (s8)step); PitchLo = (u8)p; PitchHi = (u8)(p >> 8); }
static void ShapeNote(int c) {                                 /* 6:ABB6: the frames in which no beat falls */
  u8 hi = PitchHi;
  if (SlideSpeed && (!SlideWait || !--SlideWait) && !--SlideClock) {
    SlideClock = SlideSpeed;
    if (!--SlideSteps) SlideSpeed = 0;
    if (SlideFlips) { SlideFlips--; Bend(c, -SlideStep); } else Bend(c, SlideStep);
  }
  if (VibWidth && !--VibClock) {
    VibClock = VibSpeed;
    if ((PitchHi & 7) | PitchLo) { Bend(c, VibStep); if (!--VibLeft) { VibLeft = VibWidth; VibStep = -VibStep; } }
  }
  if (SwellKind && (SwellKind == 2 || SwellWait == 1 || !--SwellWait) && !--SwellClock) {
    SwellClock = SwellSpeed;
    if (SwellKind == 1) { if (Volume >= SwellTo) Volume--; else Volume++; if (!((Volume ^ SwellTo) & 15)) SwellKind = 0; }
    else {
      u8 v = Volume + SwellTo;
      if (v & 0x10) Volume = v;
      if (!--SwellHold) { SwellHold = SwellWait; SwellTo = (u8)~(SwellTo - 1); }
    }
  }
  if (!EffectOn) SendNote(c, hi);
}
static void StartEffect(int c, u8 n) {                         /* 6:ACF7 */
  u16 p = rom16(6, 0xB0F3 + (n & 0xFE));
  EffectOn = n; VibWidth = 0; ram[0x522 + c] = 0;
  EffectLeft = S(p) & 15; FxVolume = S(p) & 0xF0; FxSweep = S(p + 1); FxPitchHi = S(p + 2);
  SetPtr(EffectPtr, p + 3);
}
/* 6:AAC9 */
void SoundTick(void) {
  for (int c = 0; c < 16; c += 4) if (!(SoundOn & 2)) ram[0x522 + c] = 0; else if (ram[0x522 + c]) StartEffect(c, ram[0x522 + c]);
  bool beat = Beat + Tempo > 255; Beat += Tempo;
  for (int c = 0; c < 16; c += 4) {
    if (TuneOn) {
      if (!beat) ShapeNote(c);
      else if (!--NoteLeft) {
        SlideSpeed = 0;
        if (StartVolume) { Volume = StartVolume & 0x7F; SwellKind = 1; SwellWait = SwellHold; }
        PlayTune(c, Ptr(TunePtr));
      }
    }
    if (EffectOn) {
      if (EffectLeft >= 16) EffectLeft -= 16; else { EffectLeft |= EffectLeft << 4; PlayEffect(c, Ptr(EffectPtr)); }
    }
  }
}
/* F:FF39 */
void SoundFrame(void) { hw_spend(450); hw_write(SND_CHN, SoundOn & 1 ? 0x0F : 0); SoundTick(); }
/* 6:AA84 */
void StartTune(void) {
  u8 n = ram[0xE5], on = n;
  Beat = 0; Tempo = S(0xB048 + n);
  for (int c = 0, y = (u8)(n << 3); c < 16; c += 4, y += 2, on = (u8)y) {
    TuneOn = on; SetPtr(TunePtr, rom16(6, 0xB05B + y)); NoteLeft = 1;
    FixedLength = VibWidth = SlideSpeed = Transpose = 0;
  }
}
/* F:E12B. The interrupt stays off meanwhile, it would play half a tune. */
void PlayMusic(u8 n) {
  PpuCtrl &= 0x7F; hw_write(PPUCTRL, PpuCtrl);
  ram[0xE5] = MusicNow = n;
  StartTune();
  PpuCtrl |= 0x80; hw_write(PPUCTRL, PpuCtrl);
}
/* F:E124 */
void ChangeMusic(void) { if (!(MusicWanted & 0x80)) PlayMusic(MusicWanted); }
bool MusicPlays(void) { return ram[0x481] | ram[0x485] | ram[0x489] | ram[0x48D]; }                                  /* 0:A668 */

/* 0:A603. Which music belongs to what happens now? */
void ChooseMusic(void) {
  u8 want;
  if ((Message == 0x16 || Message == 0x17) && !EndOfBall) want = 13;
  else {
    if (Message == 0x16 || Message == 0x17) MessageTimer = 1;
    u8 way = ram[0xE2];
    if (way && !(way & 0x80)) { ram[0xE2] = 0xFF; want = way == 1 ? 12 : BonusStage < 2 ? 16 : 14; }          /* 1 a stage opens, 2 the ball is in */
    else {
      if (!(MusicWanted & 0x80)) return;
      want = rom8(0, 0xA675 + Phase);
      if (!MusicPlays()) { MusicWanted = want; return; }
      if (!rom8(0, 0xA656 + MusicNow)) return;                 /* this one is played to its end */
    }
  }
  if (want != MusicNow) MusicWanted = want;
}

/* ---- speech -------------------------------------------------------------------------------------------------------------------
 * E:8AE4. 4 bits a sample, in banks 8-11, with one value put in between. The times are those of the original's loops. */
static u8 T(int a) { return rom8(14, a); }
static void Level(u8 v) { hw_write(0x4011, v); }
#define PairNow ram[0x2D]                               /* two samples. Never cleared: a text that begins with a pause slides from the last one of another text, a slip */
static void Slide(u8 from, u8 to) { for (;;) { Level(from); hw_spend(16); if (from == to) return; from += from < to ? 1 : -1; } }
static void Sample(u8 v) {                                     /* E:8BA8 */
  u8 half = (u8)((v - ram[0x56B]) >> 1);
  ram[0x56C] = half;
  hw_spend(55); Level((u8)(v - half) >> 2);
  hw_spend(5 * ram[0x40] + 18); ram[0x56B] = v; Level(v >> 2);
  hw_spend(5 * ram[0x41] + 8);
}
void PlaySpeech(u8 state) {
  u8 was = GameState, what = SpeechWanted;
  GameState = state;                                           /* the interrupt keeps the picture and the music going */
  u16 words = (u16)(T(0x8C27 + what) | T(0x8C2C + what) << 8);
  ram[0x40] = T(0x8C31 + what); ram[0x41] = T(0x8C36 + what);
  for (u8 n = 0;; n++) {
    u8 w = romp(0, words + n);
    if (w == 0x80) break;
    if (w & 0x80) { u8 until = FrameCount + (w & 0x7F); while (FrameCount != until) hw_spend(WAITING); }
    else {
      u8 hi = T(0x8C3C + 2 * w); int pair = hi & 0x80 ? 10 : 8; u16 p = (u16)(T(0x8C3B + 2 * w) | hi << 8 | 0x8000);
      u8 lo = romp(pair, p), more = romp(pair, p + 1); p += 2;
      PairNow = romp(pair, p++);
      Slide(0x20, (PairNow & 0xF0) >> 1);
      for (;;) {
        hw_spend(3); Sample(PairNow); hw_spend(73); Sample((u8)(PairNow << 4));
        if (!--lo) { hw_spend(7); if (--more & 0x80) break; }
        hw_spend(68); PairNow = romp(pair, p++);
      }
    }
    Slide((PairNow & 15) << 2, 0x20);
  }
  hw_write(SND_CHN, 0x0F);
  SpeechWanted = T(0x8BF0 + what); SpeechDelay = T(0x8BF5 + what);
  GameState = was;
}
