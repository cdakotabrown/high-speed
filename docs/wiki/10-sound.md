# 10 Sound
## Music with effects over it
Four voices. In the original each has two players: one for the melody, one for an effect. While an effect plays, the melody goes on counting but does not write to the voice. When the effect is over, the melody's current note is set again:

`c/sound.c`
```c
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
```
`hw_spend(n)` lets pass the n cycles that the original's instructions take at that place; they are counted so that the PC program stays on the original's frame ([docs/pc.md](../pc.md)). Read past them: the logic is the rest of the line.

So an effect takes one voice for a moment, and the tune is never out of step.

## The tempo
Not "a note lasts n frames", which allows only a few speeds. A number is added to a byte in every frame, and when it runs over, a beat falls:

`c/sound.c`
```c
bool beat = Beat + Tempo > 255; Beat += Tempo; hw_spend(18);
```

`Tempo` can be anything from 1 to 255, and the music gets faster by adding 1. In the frames between the beats, notes are shaped: slides, vibrato, swelling.

## A tune is a list of bytes
Values from `$80` on are notes, followed by their length. Below are commands: repeat this part four times, change the volume, slide, transpose. A few of them make a tune small:

`c/sound.c`
```c
case 0x01: p = Y16(p); Base = p; hw_spend(33); return p;                        /* go to */
case 0x02: EffectOn &= 0xFE; *effect = true; hw_spend(16); return p;
case 0x03: v = Y(p); Duty = v; hw_spend(49); SetVolume(c, v & 0x1F); Sweep = Y(p + 1); PitchHi = Y(p + 2); return p + 3;
case 0x04: Repeats = Y(p); SetPtr(ReturnPtr, p + 1); p = Y16(p + 1); Base = p; hw_spend(67); return p;            /* play a part n times */
case 0x05: p = Base = Ptr(ReturnPtr);                                               /* its end */
  if (--Repeats) { p = Y16(p); Base = p; hw_spend(59); return p; }
  hw_spend(29); return p + 2;
case 0x06: FixedLength = Y(p); hw_spend(17); return p + 1;
case 0x07: FixedLength = 0; hw_spend(12); return p;
```

## Write the high byte only if it changes
Writing the fourth register of a pulse voice restarts its wave, which is heard as a click. With vibrato that would be a click in every frame:

`c/sound.c`
```c
static void SendNote(int c, u8 hiBefore) {                     /* 6:ACCD. The high byte only when it changed: it restarts the wave */
  hw_spend(10); Reg(c, 0, (Duty & 0xE0) | Volume); hw_spend(4); Reg(c, 2, PitchLo); hw_spend(7);
  if (PitchHi != hiBefore) { hw_spend(2); Reg(c, 3, PitchHi); hw_spend(6); } else hw_spend(9);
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
hw_spend(5 + 37);
if (!MusicPlays()) { MusicWanted = want; hw_spend(12); return; }
if (!rom8(0, 0xA656 + MusicNow)) { hw_spend(2 + 10 + 6); return; }                         /* this one is played to its end */
```

## Speech
The original's voices are written to the output level (`$4011`), sample by sample, 4 bits each, with a value put in between. The processor does nothing else meanwhile: the game stands still, only the interrupt keeps the picture and the music going. It can be done, and it costs a lot of
the cartridge.
