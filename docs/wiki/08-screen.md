# 8 The screen
## A table higher than the screen
The original's table is two screens high. Scrolling up and down is free on the NES with horizontal mirroring, and the tiles of both screens stay where they are.

**The camera** follows the lowest ball. It moves up to 6 lines per frame, less when the ball is near the middle, and not at all in between, so that the picture does not shake with each bounce:

`c/camera.c`
```c
int d = (s16)(((BallPage[b] - 1) << 8 | BallY[b]) - (CameraY[0] | CameraY[1] << 8));
int steps = 0;                                              /* how many lines down (+) or up (-), 6 at most */
if (d < 0) steps = -6;
else if (d < 0x28) steps = d < 8 ? -5 : -(5 - d / 8);
else if (d >= 0x40) steps = d >= 0x68 ? 6 : (d - 0x38) / 8;
for (; steps > 0; steps--) CameraDown();
for (; steps < 0; steps++) CameraUp();
```

If your table fits on one screen, take that. It is easier to play, and the starter does it.

## A display that stands still
The table scrolls and the score below it does not. For that the scroll position must change in the middle of the picture. The original's cartridge (mapper 119, a relative of the MMC3) counts lines and interrupts the processor:

`c/screen.c`
```c
static void DisplayIrq(void) {                                 /* F:FAE1: the display under the table. Counted to the cycle: the new place must come after the end of a line, and before the next */
  hw_spend(2); Delay(0x0B, 1); hw_spend(6);
  PpuAt(0x2000); hw_spend(2); FourBanks(0x10);
  Delay(4, 1); hw_spend(5);
  hw_read(PPUSTATUS); hw_spend(2); PpuAt(0x2A40); hw_write(PPUSCROLL, ScrollXBefore);
  hw_spend(8); hw_write(MMC3_IRQOFF, 0); hw_spend(2); hw_write(MMC3_IRQON, 0);
  hw_spend(2); hw_write(MMC3_IRQLATCH, 0x11); hw_spend(2); hw_write(MMC3_IRQRELOAD, 1); hw_write(MMC3_IRQON, 1);
  ram[0x4E] = 1; ram[0x47A] = 0x14; hw_spend(11);
  SetSplitHandler(0);
```

- The new position has to be set between two lines. That is why it waits exactly; a few cycles off and the split trembles.
- The same interrupts change the tile banks on the way down, so the table uses more than the 256 different background tiles that one bank set allows.
- Without such a mapper you have sprite 0: a sprite that the picture unit reports when it is drawn. It gives one split, and waiting for it costs time.

## Only copy in the blank
In the blank there is time for the sprites and about 100 to 150 bytes more, less if your code is clumsy. The original sends per frame: half of the display (7 tiles), 5 single digits, one tile of a moving part of the picture, 5 bytes of colours, and the
64 bytes of the ball's picture. All were made in the frame before.

The starter sends 9 bytes, always the same ones: the score as finished tile numbers. Comparing whether something has changed costs more than sending it.

## Moving parts in the background
Doors, gates and signs of the original are background tiles. A tile is read in one frame and written in the next, so a change of 30 tiles takes a second, and the player sees it as an animation.

`c/screen.c`
```c
} else if (!ram[0xF1]) {                                     /* a moving part of the table's picture: one tile is read ... */
  SetBgBanksNow(ram[0xF3]);
  PpuAt((u16)(ram[0xBE] << 8 | ram[0xBD])); hw_read(PPUDATA);
  for (int i = 0; i < 16; i++) ram[0x782 + i] = hw_read(PPUDATA);
} else {                                                     /* ... and written in the next frame */
  PpuAt((u16)(ram[0xC0] << 8 | ram[0xBF]));
  for (int i = 0; i < 16; i++) PpuPut(ram[0x782 + i]);
```

A thing that needs such a picture waits until it is complete before it appears.

## Perspective for free
The original's table looks as if it leaned back: it is narrower at the top. The balls know nothing of it. They move on a flat table, and only when a ball is drawn its x is pulled towards the middle, by its height:

`c/camera.c`
```c
u16 depth = (u16)(0x0221 - (BallPage[b] << 8 | BallY[b]));
bool right = BallX[b] & 0x80;
u8 column = (right ? BallX[b] : 0x7F - BallX[b]) & 0x7F, slope = rom8(0, 0xA599 + column);
u16 in = slope ? depth / slope : 0xFFFF;
BallScreenX[b] = (u8)(right ? BallX[b] - in : BallX[b] + in);
```

One table with 128 entries. All collisions stay rectangular.

## The mapper
The original needs 128 KiB of program and tables, 64 KiB of tiles and 8 KiB of tile memory for the ball. For a first game NROM (32 + 8 KiB) is enough: the starter uses 9 KiB of its 16. When it gets tight, MMC3 is the usual choice: line counter, small banks, and every emulator
and flash cartridge knows it.
