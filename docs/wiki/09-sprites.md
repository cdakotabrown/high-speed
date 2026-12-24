# 9 Sprites
64 sprites of 8 x 8 pixels, and at most **8 in one line**: the ninth is not drawn. Pinball needs many small things in one line, two flippers and a ball at least.

## Who is left out?
The first in the list are drawn. So the order is a decision:

1. **The balls first.** The player must never lose sight of them.
2. **The rest takes turns.** The original draws its lamps in changing order. Too many in a line flicker, and none is gone:

`c/lamps.c`
```c
void DrawLamps(void) {
  if (TiltLeft & 0x80 || !OamNext) return;
  int phase = FrameCount & 3, step = phase < 2 ? -2 : 2;
  for (int i = phase < 2 ? 0x83 - phase : phase & 1; i >= 0 && i < 0x84; i += step) {
    int y = T(0xDD0E + i) - CameraY[0];
    if (!(Lamps[T(0xDC8A + i)] & T(0xDF1E + i)) || y < 0 || y >= 0x92) continue;
    u8 *s = &OamPage[OamNext];
    s[0] = (u8)y; s[1] = T(0xDD92 + i); s[2] = T(0xDE9A + i); s[3] = T(0xDE16 + i) - ScrollX;
    OamNext += 4;
    if (!OamNext) return;
```

132 lamps, half of them in each frame, every second time backwards.

The starter changes which flipper comes first:

`docs/wiki/example/src/draw.s`
```asm
lda frame                     ; the flippers take turns in being first
and #1
tax
jsr @flipper
```

First in the list also means **in front**. The original draws a ball before or after the flippers, by whether it lies on one or is beside it:

`c/frame.c`
```c
DrawFlippers();
for (int b = 2; b >= 0; b--) if (!BallLayer[b]) DrawBall(b);
```

## A list that fills up
One number for the next free place. Whoever draws, takes places and moves it on; at the end the rest is put below the picture. In the original it becomes 0 when the list is full, since 256 does not fit a byte, and everybody asks for 0 first. If you forget that, the
65th sprite overwrites the first: the ball.

`c/screen.c`
```c
void HideSprites(u8 from) { hw_spend(from ? 17 + (256 - from) * 4 : 17); for (int s = from; s && s < 256; s += 4) OamPage[s] = 0xF8; }
```

## The ball
The starter's ball is one tile. The original's is 16 x 16 pixels and seems to roll: there are pictures of it for each place on the table, so that the light always comes from the same side. What lies above the ball, a ramp for example, is cut out of the picture with a mask, bit by bit, and the
result is sent as new tiles. That needs tile memory on the cartridge (CHR RAM) and a good part of a frame.

Cheaper: give the ball the attribute "behind the background" while it is under a ramp. The background's colour 0 stays transparent.

## Points that rise from where something was hit
Two of them, which take turns, each for 30 frames. They tell the player what counted better than any display does:

`c/rules.c`
```c
void ScorePopup(u8 kind, u8 x, u8 y) {
  int slot = PopupPic[1] & 0x80 ? 1 : PopupPic[0] & 0x80 ? 0 : PopupTime[0] < PopupTime[1] ? 0 : 1;
  PopupPic[slot] = (u8)(kind * 3); PopupX[slot] = x; PopupY[slot] = y; PopupTime[slot] = 30;
```

## Things on the table
What walks and flies on the original's table is a small state machine. Four places; each has a number for what it does now, and a table of routines. To change its behaviour it changes its number:

`c/objects.c`
```c
static void Kind17(int i) {                                    /* 2:B9EE */
  u8 b = Victim[i];
  if (b & 0x80) {
    if (ObjX[i] != 0x78) { if (ObjX[i] >= 0xA8) ObjX[i]--; ObjX[i]--; ShowSnatcher(i, 0, 6); return; }
    b = NearBall(i, 7);
    if (b == NONE) { ShowSnatcher(i, 0, 6); return; }
```

A thing never touches the ball's physics. It writes a byte that says "ball 1 is mine now" (`CarriedBy`), and the ball's own routine respects it.
