# 1 The frame
An NES draws 60 pictures a second (50 on PAL). Between two of them you have about 29,780 processor cycles, and only in the first 2,273, the vertical blank, may you change the picture. So each frame has two halves:

1. **In the blank**: copy what is ready. Sprites, some tiles, colours, scroll position.
2. **After it**: read the pad, move the game, prepare the next picture in memory.

## What the original does
The whole game runs inside the blank interrupt (NMI). One number, `GameState`, picks the routine; each screen has a few.

`c/screens.c`
```c
hw_spend(77); hw_write(PPUCTRL, 8); hw_spend(2); hw_write(PPUMASK, 0); hw_write(OAMADDR, 0); hw_read(PPUSTATUS); hw_spend(2); hw_write(OAMDMA, 2);
hw_spend(26 + (s >= 0x12) + (s >= 0x13));                    /* the jump through the table at 1:CFED */
switch (s) {
  case 0x00: case 0x04: PlayNmi(); break;
  case 0x06: case 0x08: case 0x0A: SignFrame(); break;
  case 0x0C: ShootAgain(); break;
  case 0x0E: case 0x12: TitleFades(); break;
```
`hw_spend(n)` lets pass the n cycles that the original's instructions take at that place; they are counted so that the PC program stays on the original's frame ([docs/pc.md](../pc.md)). Read past them: the logic is the rest of the line.
and so on, one line for each screen.

During play that is: copy, then this. The order is the design:

`c/frame.c`
```c
void PlayFrame(void) {
  FlashPolice();
  MovePictureParts();                             /* moving parts of the table's picture */
  BallOrder = T(0xD8B3 + BallOrder);                           /* 0-5: which of several balls comes first */
  MusicWanted = 0xFF;
  ChooseMusic();                                /* which music */
  ClearFrameScore();
  ReadPads();                               /* the pads */

  NudgeTable();
  UpdateBalls();
  UpdateFlippers();
  SoundFrame();                               /* the sound player */
  PlungerAndItsPicture();
  if (GameState == 4) { Fade(true, 0, 6); SetSplits(); }
  else {
    SetSplits();                             /* where the interrupt splits the picture */
    PickTextHalf();
    PickMessageText();                              /* text */
    DrawDisplay();
    NextRandom();
    ram[0xDD] = 7;
    if (FrameCount & 1) { UpdateLamps(); if (EndOfBallAndMessage()) return; }
    else { ServeNextBall(); DrawBallPicture(); }
```

- **Balls before flippers.** The flippers then look whether their line has passed a ball ([page 4](04-flippers.md)).
- **Points are collected** in `ScoreAdd` during the frame and added once at the end. The jackpot adds the same number ([page 6](06-rules.md)).
- **Work is spread**: lamps, messages and things on the table in odd frames; the ball's picture in even ones. 30 times a second is enough for all that is not the ball or a flipper.
- **Sound in the middle**, after the balls, so that a hit is heard in the frame it happens.

If a frame takes too long, the next interrupt simply throws the rest of it away. That happens in the original's title and menu, and it is a trap: whatever stood at the end is skipped.

## What is better done otherwise
With the game in the main loop, and an interrupt that only copies what is ready, a slow frame would cost a repeated picture and nothing else.
