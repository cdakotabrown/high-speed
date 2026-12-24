/* Moving a ball through the table. Collision is a bitmap: the table is a map of 8x8 tiles, a set bit is solid.
 * A frame's movement is walked one pixel in x and one in y at a time, so no speed lets a ball jump through a wall. */
#include "game.h"

enum { MAP_ROWS = 0xB800, TILE_BITS = 0xB000 };                /* bank 8 */

/* E:8F0F. The tile under the ball. Rows whose table entry has no address depend on something that moves:
 * flippers have a set of rows for each of their three collision frames, a broken flipper has its own. */
static u8 TileUnder(int b) {
  int line = ((BallPage[b] - 1) & 1) << 8 | BallY[b];
  int row = (line >> 2) & 0xFE;
  u8 lo = rom8(8, MAP_ROWS + row), hi = rom8(8, MAP_ROWS + row + 1);
  if (!hi) {
    u8 frame; bool broken = false;
    if (lo >= 0x3A) {                                          /* the place of object 2 and the jail's door */
      u8 k = ram[0x67D];
      if (JailDoor || BonusStage || k == 0x1B || k == 0x1C) frame = 0;
      else frame = k == 0x22 || k == 0x1A ? 0x0C : 0x06;
    } else {
      if (BallY[b] & 0x80) { frame = FlipLeftRight[BallX[b] >= 0x78]; broken = frame & 0x80; }
      else frame = FlipUpper & 0x80 ? 0 : FlipUpper;
      frame &= 6;
    }
    int e = broken ? rom8(15, 0xEC46 + (u8)((lo - 0x22) >> 1)) : lo * 2 + frame;
    hi = rom8(8, MAP_ROWS + (u8)e + 1); lo = rom8(8, MAP_ROWS + (u8)e);
  }
  return romp(8, (hi << 8 | lo) + (u8)((BallX[b] >> 3) - 5));
}
static bool Solid(int b, u8 tile) { return rom8(8, TILE_BITS + tile * 8 + (BallY[b] & 7)) & 0x80 >> (BallX[b] & 7); }

/* One axis, one step: true if the ball went on by a pixel. The fraction is added after the whole pixels. */
static bool StepX(int b, u8 *whole, u8 *frac) {
  int dir = BallLeft[b] ? -1 : 1;
  if ((s8)--*whole < 0) {
    int s = BallXSub[b] + dir * *frac;
    BallXSub[b] = (u8)s; *frac = 0;
    if (s >= 0 && s < 256) return false;
  }
  BallX[b] = (u8)(BallX[b] + dir);
  return true;
}
static bool StepY(int b, u8 *whole, u8 *frac) {
  int dir = BallUp[b] ? -1 : 1;
  if ((s8)--*whole < 0) {
    int s = BallYSub[b] + dir * *frac;
    BallYSub[b] = (u8)s; *frac = 0;
    if (s >= 0 && s < 256) return false;
  }
  int line = (BallPage[b] << 8 | BallY[b]) + dir;
  BallY[b] = (u8)line; BallPage[b] = (u8)(line >> 8);
  return true;
}

/* E:8C7B (written out four times there, once for each pair of directions) */
void WalkBall(int b) {
  StepsLeft[0] = BallVXLo[b]; StepsLeft[1] = BallVXHi[b]; StepsLeft[2] = BallVYLo[b]; StepsLeft[3] = BallVYHi[b];
  StartXSub[b] = BallXSub[b]; StartX[b] = BallX[b];
  StartYSub[b] = BallYSub[b]; StartY[b] = BallY[b]; StartPage[b] = BallPage[b];
  u8 tile = TileUnder(b);
  for (;;) {
    FreePos[0] = BallXSub[b]; FreePos[1] = BallX[b];
    FreePos[2] = BallYSub[b]; FreePos[3] = BallY[b]; FreePos[4] = BallPage[b];
    bool x = StepX(b, &StepsLeft[1], &StepsLeft[0]);
    bool y = StepY(b, &StepsLeft[3], &StepsLeft[2]);
    if (!x && !y) { MarkFreeMove(b, tile); return; }
    if (BallX[b] >> 3 != FreePos[1] >> 3 || BallY[b] >> 3 != FreePos[3] >> 3) tile = TileUnder(b);
    if (Solid(b, tile)) { MarkHit(b, tile); return; }
  }
}

/* ---- lanes: tiles that notice a ball that rolls over them ----------------------------------------------------------- */
/* 0:BE72. A lane counts once and is then deaf for a while. The first inlane of a ball loads the kickback. */
static bool LaneIsReady(int timer) {
  if (ram[timer]) return false;
  ram[timer] = 0x20;
  if (timer == 0x88 || timer == 0x89) {
    RampShot[timer == 0x88] = 0x8C;
    if (!KickbackLoaded) { KickbackUsed = 0; KickbackLoaded++; }
  }
  return true;
}
/* 0:BE9F. Shoots the ball back up the outlane, on rails. */
static void Kickback(int b, int side) {
  AddSpeed(3);
  ram[0xD7 + side] = 0;
  PathKickout[b] = (u8)(side * 2);
  SetRailPos(b, (u8)(side * 2));                               /* the right one starts at 2: A still holds the path */
  RailVelLo[b] = 0; RailVelHi[b] = 1;
  SoundCh3 = 0x3E;
}
static void OutlaneLost(u8 x) { ScorePopup(6, x, 0xD0); AddSpeed(3); SoundCh3 = 0x1A; }              /* 0:BED5 */
static void Inlane(u8 x) { ScorePopup(3, x, 0xD0); AddSpeed(RampCount ? 2 : 1); SoundCh2 = 0x10; }  /* 0:BF09 */

/* 0:BF2A. The whole way was free. */
void MarkFreeMove(int b, u8 tile) {
  StuckBounces[b] = 0; SaverHits[b] = 0;
  WasFree[b] = 1;
  if (!BounceSeen[b]) BounceSeen[b]++;
  if (TiltLeft & 0x80) return;
  switch (tile) {
    case TILE_KICKBACK:                                        /* left outlane */
      if (!KickbackUsed) { KickbackUsed++; Kickback(b, 0); }
      else if (LaneIsReady(0x87)) { LanePost = (NextRandom() & 7) | 8; OutlaneLost(0x26); }
      break;
    case TILE_RIGHT_OUTLANE:
      if (ram[0x9B] & 0xC0) { ram[0x9B] -= 0x40; Kickback(b, 1); }
      else if (LaneIsReady(0x8A)) OutlaneLost(0xAC);
      break;
    case TILE_LEFT_INLANE: if (LaneIsReady(0x88)) Inlane(0x34); break;
    case TILE_RIGHT_INLANE: if (LaneIsReady(0x89)) Inlane(0xA0); break;
  }
}
/* 0:BF59. Ran into something: remember the last free place. The bounce comes after all balls have moved. */
void MarkHit(int b, u8 tile) {
  NoHit[b]--; HitCount++;
  HitTile[b] = tile;
  HitXSub[b] = FreePos[0]; HitX[b] = FreePos[1]; HitYSub[b] = FreePos[2]; HitY[b] = FreePos[3]; HitPage[b] = FreePos[4];
  if (FreePos[3] < 0x40 || FreePos[3] >= 0x80) ram[0xB8] = 0;
}
/* 0:BF88 */
void RestoreStartPosition(int b) {
  BallXSub[b] = StartXSub[b]; BallX[b] = StartX[b]; BallYSub[b] = StartYSub[b]; BallY[b] = StartY[b]; BallPage[b] = StartPage[b];
}
/* 0:BFA7. The bounce. The ball stands on the pixel it wanted to enter; that pixel tells the quarter of the tile.
 * Returns the ball, or what the original has in X instead of it after the lit gear target was hit. */
int ResolveHit(int b) {
  WallSound = BallSpeed[b] >= 0x20 ? 2 : 0;
  HitPixelXFull = BallX[b]; HitPixelYFull = BallY[b];
  HitPixelX[0] = BallX[b] & 7; HitPixelX[1] = BallY[b] & 7;
  BallXSub[b] = HitXSub[b]; BallX[b] = HitX[b]; BallYSub[b] = HitYSub[b]; BallY[b] = HitY[b]; BallPage[b] = HitPage[b];
  int gear = BounceOffWall(b, (HitPixelX[0] >= 4) + 2 * (HitPixelX[1] >= 4));
  return gear < 0 ? b : gear;
}
