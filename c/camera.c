/* The table is higher than the screen. The camera follows the lowest ball; the score line below is a second picture that a
 * scanline interrupt switches in, so it stays where it is. */
#include "game.h"
enum { CAMERA_BOTTOM = 0x6C, CAMERA_TOP = 8, PICTURE_LINES = 240 };

void CameraDown(void) {                                                                             /* F:F871 */
  if (!(GameState & 0x80) && CameraY[0] == CAMERA_BOTTOM && !CameraY[1]) return;
  if (!++CameraY[0]) CameraY[1]++;
  ScrollY = ScrollY + 1 >= PICTURE_LINES ? (u8)(ScrollY + 1 - PICTURE_LINES) : ScrollY + 1;
}
void CameraUp(void) {                                                                               /* F:F893 */
  if (!CameraY[0]--) CameraY[1]--;
  if (!CameraY[1] && CameraY[0] < CAMERA_TOP) { CameraY[0] = ScrollY = CAMERA_TOP; return; }
  ScrollY = ScrollY ? ScrollY - 1 : PICTURE_LINES - 1;
}
static int Line(int b) { return BallPage[b] << 16 | BallY[b] << 8 | BallYSub[b]; }
static bool Waits(int b) { return (PathLock[b] == 1 || PathLock[b] == 3) && !PathFirst[b]; }        /* in a lock */

/* E:9768-983A */
static int LowestBall(void) {
  int best = 2;
  for (int b = 1; b >= 0; b--) {
    if (BallGone[best]) { best = b; continue; }
    if (BallGone[b]) continue;
    if (Waits(best)) { best = b; continue; }
    if (Waits(b)) continue;
    if (Line(best) < Line(b)) best = b;
  }
  return best;
}
/* E:98xx. The table is drawn in perspective: the higher up, the narrower. Balls move on a flat table;
 * their place on the screen is pulled towards the middle (x = $7F) by (545 - line) / slope of that column. */
static void PlaceSprite(int b) {
  BallTile[b] = (u8)(b * 4) | 0xF0;
  u16 depth = (u16)(0x0221 - (BallPage[b] << 8 | BallY[b]));
  bool right = BallX[b] & 0x80;
  u8 column = (right ? BallX[b] : 0x7F - BallX[b]) & 0x7F, slope = rom8(0, 0xA599 + column);
  u16 in = slope ? depth / slope : 0xFFFF;
  BallScreenX[b] = (u8)(right ? BallX[b] - in : BallX[b] + in);
  if (!(CarriedBy[b] & 0x80)) BallScreenX[b] = ram[0x673 + CarriedBy[b]];

  int line = BallPage[b] << 8 | BallY[b], below = line - (CameraY[0] | CameraY[1] << 8) + 0x17;
  if (below < 0) BallScreenY[b] = 0;
  else if ((below & 0xFF) < 0x90) BallScreenY[b] = (u8)below;   /* in the scrolling part */
  else BallScreenY[b] = line >= 0x1E5 ? (u8)(line - 0x1E5 + 0x90) : 0;   /* in the fixed part with the flippers, or out of view */
  u8 lift = PathSink[b];
  if (lift & 0x80) {
    lift = PathChopper[b];
    if (lift & 0x80) return;
    BallScreenX[b] = ram[0x675];
  }
  BallScreenY[b] -= lift >> 1;
}
/* False if it gave up early. */
bool FollowBall(void) {
  int b = CameraBall = (u8)LowestBall();
  u8 k = ram[0x67D];
  bool falling = (k == 0x24 || k == 0x25 || k == 0x2B) && ram[0xD0];
  if (falling || BallsToServe) CameraDown();
  else {
    if (BallGone[b] || EndOfBall) return false;
    int d = (s16)(((BallPage[b] - 1) << 8 | BallY[b]) - (CameraY[0] | CameraY[1] << 8));
    int steps = 0;                                              /* how many lines down (+) or up (-), 6 at most */
    if (d < 0) steps = -6;
    else if (d < 0x28) steps = d < 8 ? -5 : -(5 - d / 8);
    else if (d >= 0x40) steps = d >= 0x68 ? 6 : (d - 0x38) / 8;
    for (; steps > 0; steps--) CameraDown();
    for (; steps < 0; steps++) CameraUp();
  }
  for (b = 2; b >= 0; b--) {
    CurBall = (u8)b;
    if (!BallGone[b]) PlaceSprite(b);
  }
  return true;
}
