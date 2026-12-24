# 10 Sound
## Music with effects over it
Four voices. In the original each has two players: one for the melody, one for an effect. While an effect plays, the melody goes on counting but does not write to the voice. When the effect is over, the melody's current note is set again:

`c/sound.c`
```c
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
```

So an effect takes one voice for a moment, and the tune is never out of step.

## The tempo
Not "a note lasts n frames", which allows only a few speeds. A number is added to a byte in every frame, and when it runs over, a beat falls:

`c/sound.c`
```c
bool beat = Beat + Tempo > 255; Beat += Tempo;
```

`Tempo` can be anything from 1 to 255, and the music gets faster by adding 1. In the frames between the beats, notes are shaped: slides, vibrato, swelling.

## A tune is a list of bytes
Values from `$80` on are notes, followed by their length. Below are commands: repeat this part four times, change the volume, slide, transpose. A few of them make a tune small:

`c/sound.c`
```c
case 0x01: return S16(p);                             /* go to */
case 0x02: EffectOn &= 0xFE; *effect = true; return p;
case 0x03: Duty = S(p); SetVolume(c, S(p) & 0x1F); Sweep = S(p + 1); PitchHi = S(p + 2); return p + 3;
case 0x04: Repeats = S(p); SetPtr(ReturnPtr, p + 1); return S16(p + 1);            /* play a part n times */
case 0x05: p = Ptr(ReturnPtr); return --Repeats ? S16(p) : p + 2;                  /* its end */
case 0x06: FixedLength = S(p); return p + 1;
case 0x07: FixedLength = 0; return p;
```

## Write the high byte only if it changes
Writing the fourth register of a pulse voice restarts its wave, which is heard as a click. With vibrato that would be a click in every frame:

`c/sound.c`
```c
static void SendNote(int c, u8 hiBefore) {                     /* 6:ACCD. The high byte only when it changed: it restarts the wave */
  Reg(c, 0, (Duty & 0xE0) | Volume); Reg(c, 2, PitchLo);
  if (PitchHi != hiBefore) Reg(c, 3, PitchHi);
}
```

## The starter's player
One voice, no music: an effect is a list of volume, pitch and length. The more important effect wins.

`docs/wiki/example/src/sound.s`
```asm
fx_bumper: .byte $BC,$C0,$00,2, $BA,$90,$00,2, $B7,$C0,$00,2, $B4,$90,$00,2, 0
```

For music take an existing player, FamiStudio's or FamiTone, and reserve a voice for effects.

## Which music?
In the original one routine looks at the state of the game and says which tune belongs to it. If it is another one than now, it is changed. No event ever starts music by itself:

`c/sound.c`
```c
want = rom8(0, 0xA675 + Phase);
if (!MusicPlays()) { MusicWanted = want; return; }
if (!rom8(0, 0xA656 + MusicNow)) return;                 /* this one is played to its end */
```

## Speech
The original's voices are written to the output level (`$4011`), sample by sample, 4 bits each, with a value put in between. The processor does nothing else meanwhile: the game stands still, only the interrupt keeps the picture and the music going. It can be done, and it costs a lot of
the cartridge.
