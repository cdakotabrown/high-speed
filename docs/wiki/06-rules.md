# 6 Rules
## Rules change numbers, others look at them
Nothing in the rules draws or plays anything. A hit changes a number; later in the frame the lamps, the display and the sound player look at the numbers and do their part. Rules stay short that way, and you can test them without a picture.

## The story is one number
`Phase`: 0 to 2 the green, yellow and red lights are to be hit, 3 all are lit and the player may run the red light, 4 the chase, 5 and 6 balls get locked, 7 and 8 multiball with the jackpot open, 9 and 10 the jackpot is taken. Everything asks it: which target counts, which
lamp blinks, which music plays, what a lock does.

`c/rules.c`
```c
static void HitOneLight(u8 colour, int light) {
  if (!(colour & rom8(0, 0xB4A9 + Phase)) || (colour & LightLit[light])) { AddScore(2, 10); return; }
  AddSpeed(1);
  AddScore(1, 1);
  LightLit[light] |= colour;
  u8 full = rom8(0, 0xB4B4 + Phase);
  for (int i = 2; i >= 0; i--) if (LightLit[i] != full) return;
  if (Phase < 2) Phase++;
  else if (Phase == 2) { ShowMessage(6); ram[0xE9] = 2; LockHoles = 0xFF; Phase++; }
  else if (Phase == 4) { LocksOpen--; ShowMessage(0x20); }
}
```

One hit on a wanted light, and everything that follows from it: points, speed on the dial, the bit for the lamp, and if all three have it, the next phase. Lit targets are bits, so "are they all lit?" is a comparison.

## Score
Four bytes with two decimal digits each. It adds without decimal mode, which the NES does not have, and shows without a long division:

`docs/wiki/example/src/rules.s`
```asm
add_score:
@pair:
  clc
  adc score,y
  cmp #100
  bcc @fits
  sbc #100                      ; (carry is set)
  sta score,y
  lda #1
  dey
  bpl @pair
  rts
```

`lda #10`, `ldy #2`, `jsr add_score` is a thousand points. The original adds to a sum for the frame first. In multiball the same sum also goes into the jackpot, so every point makes it grow:

`c/frame.c`
```c
void GrowJackpot(void) {
  if (Phase < 7 || Phase >= 9) return;
  int carry = 0;
  for (int i = 3; i >= 0; i--) {
    u8 v = (u8)(Jackpot[i] + ScoreAdd[i] + carry);
    carry = v >= 100;
    Jackpot[i] = carry ? v - 100 : v;
  }
  if (Jackpot[0] >= 2) { Jackpot[0] = 2; Jackpot[1] = Jackpot[2] = Jackpot[3] = 0; }
}
```

Decide what happens at the top. The original stays at 99,999,990 once it is reached.

## Lamps
Every other frame, all lamps are made anew from the state of the rules. No lamp is ever switched on or off from somewhere else, so none can be forgotten:

`c/lamps.c`
```c
void UpdateLamps(void) {
  for (int i = 0; i < 18; i++) Lamps[i] = 0;
  if (BumperTimer) { Lamps[2] = BumperHit; BumperTimer--; }
  if (LampShow()) return;
  TrafficLights(); Speedometer(); Gears(); Ramps();
  Lamps[BONUS_X] = T(0xD877 + BonusX);
  JailAndExtraBall(); Locks();
```

Blinking is one bit of the frame counter. A light that is still wanted blinks, one that is done stays on. A show for a jackpot simply takes over (`if (LampShow()) return;`) and leaves no trace in the rules.

## Messages
A message has a number, and each number has a priority. "Bumper" never covers "Jackpot":

`c/rules.c`
```c
void ShowMessage(u8 id) {
  MessagePriority = rom8(0, 0xB3D3 + Message);
  if (rom8(0, 0xB3D3 + id) < MessagePriority) return;
  Message = id;
  MessageAnim[1] = rom8(0, 0xB387 + id); MessageAnim[0] = rom8(0, 0xB3AD + id);
  MessageTimer = 90;
}
```

The same idea in the starter for sounds, where the number is the priority:

`docs/wiki/example/src/rules.s`
```asm
want_sound:                     ; A = sound; the more important one wins
  cmp sound
  bcc :+
  sta sound
: rts
```

## Targets
Targets are not a kind of wall in the original. After a bounce it asks whether the ball is within one of five boxes, and a table by the ball's place in it says which of the targets it was. One hit can touch two that stand close together, and both count.

## Lanes
A lane is a tile of the collision map without a wall in it. When a ball ends its way free on such a tile, the lane counts, and is then deaf for 32 frames, because the ball stays in it for a while:

`c/walk.c`
```c
static bool LaneIsReady(int timer) {
  if (ram[timer]) return false;
  ram[timer] = 0x20;
```

## Nudging and tilt
A push moves the picture by a pixel and gives every ball a little speed. Pushes are counted, and once a second the count is looked at:

`c/frame.c`
```c
if (--TiltClock & 0x80) {
  TiltClock = 60;
  if ((NudgesLeft >= NudgesRight ? NudgesLeft : NudgesRight) >= 7 && !(TiltLeft & 0x80)) {
    TiltLeft--;
    ShowMessage(TiltLeft & 0x80 ? 0x11 : 0x0F);              /* tilt, or a warning */
  }
  NudgesLeft = NudgesRight = 0;
```

Seven in a second cost a warning, and when there is none left the table is dead until the ball is gone. Forgiving, because a player who gets a warning wants to know why.

## Help the player without telling
The posts between inlane and outlane decide a little: a slow ball is pulled into the outlane if the kickback is ready to save it, and now and then if it is not. A "saver" can give a ball back once. And a ball that comes out of the jail brings one of the missing lights for free, any of them:

`c/rules.c`
```c
void LightNextTarget(void) {
  if (Phase >= 3) return;
  u8 colour = rom8(0, 0xBCFE + Phase);
  int light = NextRandom() & 3;
  if (light == 3) light = 2;
  while (LightLit[light] & colour) light = (light + 1) % 3;
  HitLight(colour, light);
}
```
