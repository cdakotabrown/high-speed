/* The example's game logic in C, to be read next to the .s files in src, which does the same byte for byte.
 *   model check          reads lines "F <hex>" from the running ROM (test/run.py) and compares every frame
 *   model play <n> <f>   plays n games of f frames by itself and tells how the table behaves: for tuning */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tables.h"
typedef uint8_t u8; typedef uint16_t u16; typedef int8_t s8; typedef int16_t s16;
enum { BALLS = 2, NONE = 0, FREE = 1, RAIL = 2 };
enum { P_RIGHT = 1, P_LEFT = 2, P_DOWN = 4, P_UP = 8, P_START = 16, P_SELECT = 32, P_B = 64, P_A = 128 };
/* the same order as in src/state.inc: this is what is compared */
static struct {
  u8 frame, pad, pad_new, rng[2], playing, balls_left, pull, flip[2], score[4], sound;
  u8 kind[BALLS], xs[BALLS], x[BALLS], ys[BALLS], y[BALLS], vxl[BALLS], vxh[BALLS], vyl[BALLS], vyh[BALLS];
  u8 path[BALLS], ps[BALLS], p[BALLS], over[BALLS], still[BALLS], lastx[BALLS], lasty[BALLS];
} S;
enum { GRAVITY = 9, MAX_FALL = 0x0480, SPEED_MAX = 150, STUCK = 60, S_WALL = 1, S_SLING, S_BUMPER, S_FLIP, S_RAMP, S_LOST };

static s16 vx(int b) { return (s16)(S.vxl[b] | S.vxh[b] << 8); }
static s16 vy(int b) { return (s16)(S.vyl[b] | S.vyh[b] << 8); }
static void set_vx(int b, int v) { S.vxl[b] = (u8)v; S.vxh[b] = (u8)(v >> 8); }
static void set_vy(int b, int v) { S.vyl[b] = (u8)v; S.vyh[b] = (u8)(v >> 8); }
static void sound(u8 n) { if (n > S.sound) S.sound = n; }          /* the more important one wins */

static u8 random_byte(void) {                                      /* 16-bit shift register, never 0 */
  u16 r = (u16)(S.rng[0] | S.rng[1] << 8);
  r = r & 1 ? (r >> 1) ^ 0xB400 : r >> 1;
  S.rng[0] = (u8)r; S.rng[1] = (u8)(r >> 8);
  return S.rng[0];
}
/* score: four bytes with two decimal digits each, 0 = the highest */
static void add_score(int pair, u8 n) {
  for (; pair >= 0; pair--, n = 1) { u8 v = S.score[pair] + n; if (v < 100) { S.score[pair] = v; return; } S.score[pair] = v - 100; }
}

/* ---- speed and angle ---------------------------------------------------------------------------------------------------- */
static u8 speed, angle;                                            /* 1/32 pixel per frame; 0 up, 64 right, 128 down, 192 left */
static void to_polar(int b) {
  u16 ax = (u16)abs(vx(b)), ay = (u16)abs(vy(b)); u8 cx = (u8)(ax >> 3), cy = (u8)(ay >> 3);
  u16 sum = (u16)(cx * cx + cy * cy);
  speed = 0; for (int bit = 0x80; bit; bit >>= 1) if ((speed | bit) * (speed | bit) <= sum) speed |= (u8)bit;
  for (int i = 0; i < 11 && !((ax | ay) & 0x0800); i++) { ax <<= 1; ay <<= 1; }
  u8 q = arctan[(ax >> 8 & 15) << 4 | (ay >> 8 & 15)];
  bool left = S.vxh[b] & 0x80, up = S.vyh[b] & 0x80;
  angle = up ? left ? -q : q : left ? 128 + q : 128 - q;
}
static void from_polar(int b) {
  int x = speed * sine[angle] >> 4, y = speed * sine[(u8)(angle + 64)] >> 4;
  set_vx(b, angle >= 128 ? -x : x); set_vy(b, (u8)(angle + 64) < 128 ? -y : y);
}

/* ---- the bounce ----------------------------------------------------------------------------------------------------------- */
static void enter_path(int b, u8 path, s16 v) { S.kind[b] = RAIL; S.path[b] = path; S.p[b] = S.ps[b] = 0; set_vx(b, v); }
static void bounce(int b, u8 wall) {
  u8 n = wall & 0xFC, mat = wall & 3;
  bool up = S.vyh[b] & 0x80;
  to_polar(b);
  if (mat == 3 && up && speed >= 40) { enter_path(b, 1, (s16)(speed << 3)); add_score(2, 10); sound(S_RAMP); return; }
  u8 r = n + 128 - angle;                                          /* the new way, counted from the wall's normal: new = 2n + 128 - old */
  if ((u8)(r + 64) < 128) {                                        /* else it is leaving already */
    bool minus = r & 0x80; u8 m = minus ? -r : r;                  /* 0 straight off the wall .. 64 along it */
    if (mat != 1) {
      if (m < 24) speed -= speed >> 2; else if (m < 44) speed -= speed >> 3;                /* hard hits lose speed ... */
      m += (u8)(64 - m) >> 2;                                      /* ... and flatten, so that a ball can begin to roll */
    }
    angle = minus ? n - m : n + m;
    if (mat == 1) { speed += 40; angle += (random_byte() & 15) - 8; add_score(2, 1); sound(S_BUMPER); }
    else if (mat == 2 && speed >= 24) { speed += 48; angle = n + (random_byte() & 7) - 4; add_score(3, 10); sound(S_SLING); }
    else if (speed >= 32) sound(S_WALL);
    if (speed > SPEED_MAX) speed = SPEED_MAX;
    from_polar(b);
  }
  set_vx(b, vx(b) + (s8)roll_push[wall >> 2]);
}

/* ---- a frame of flight ----------------------------------------------------------------------------------------------------- */
static u8 tile_at(u8 x, u8 y) { return col_map[(y >> 3) * 32 + (x >> 3)]; }
static bool solid(u8 x, u8 y) { return col_bits[tile_at(x, y) * 8 + (y & 7)] & 0x80 >> (x & 7); }
static bool step(u8 *whole, u8 *frac, u8 *sub, u8 *pos, bool minus) {     /* one pixel on one axis; the fraction comes last */
  if (*whole) { --*whole; *pos += minus ? -1 : 1; return true; }
  int s = minus ? *sub - *frac : *sub + *frac; *frac = 0; *sub = (u8)s;
  if (s >= 0 && s < 256) return false;
  *pos += minus ? -1 : 1; return true;
}
static void fly(int b) {
  int v = vy(b) + GRAVITY; if (v > MAX_FALL) v = MAX_FALL; set_vy(b, v);
  u16 ax = (u16)abs(vx(b)), ay = (u16)abs(vy(b)); bool left = S.vxh[b] & 0x80, up = S.vyh[b] & 0x80;
  u8 wx = ax >> 8, fx = (u8)ax, wy = ay >> 8, fy = (u8)ay;
  for (;;) {
    u8 fxs = S.xs[b], fxp = S.x[b], fys = S.ys[b], fyp = S.y[b];              /* the last free place */
    bool a = step(&wx, &fx, &S.xs[b], &S.x[b], left), c = step(&wy, &fy, &S.ys[b], &S.y[b], up);
    if (!a && !c) return;
    if (!solid(S.x[b], S.y[b])) continue;
    u8 wall = col_wall[tile_at(S.x[b], S.y[b]) * 4 + ((S.y[b] & 4) >> 1 | (S.x[b] & 4) >> 2)];
    if (a && (!c || solid(S.x[b], fyp))) { S.xs[b] = fxs; S.x[b] = fxp; if (c && !solid(fxp, S.y[b])) { bounce(b, wall); return; } }
    if (c) { S.ys[b] = fys; S.y[b] = fyp; }                         /* back - but on the axis that was free it keeps its way, */
    bounce(b, wall); return;                                        /* or a ball could never roll down a slope */
  }
}

/* ---- a bead on a string ------------------------------------------------------------------------------------------------------ */
static void ride(int b) {
  int k = S.path[b], g = S.p[b] < path_peak[k] ? -path_slope[k] : path_slope[k];
  if (k == 0 && !S.p[b] && !vx(b)) { g = 0; }                      /* waits for the plunger */
  set_vx(b, vx(b) + g);
  int at = (S.p[b] << 8 | S.ps[b]) + vx(b);
  if (at < 0) {                                                    /* rolled back to the beginning */
    S.p[b] = S.ps[b] = 0;
    if (k == 0) { set_vx(b, 0); at = 0; }
    else { S.kind[b] = FREE; S.x[b] = path_x[k][0]; S.y[b] = path_y[k][0]; S.xs[b] = S.ys[b] = 0; speed = 24; angle = 120; from_polar(b); return; }
  }
  S.p[b] = (u8)(at >> 8); S.ps[b] = (u8)at;
  if (S.p[b] >= path_len[k]) {                                     /* the end: back on the table */
    S.p[b] = path_len[k]; u16 v = (u16)vx(b) >> 3; speed = v > SPEED_MAX ? SPEED_MAX : (u8)v; angle = path_exit[k];
    S.kind[b] = FREE; S.xs[b] = S.ys[b] = 0; from_polar(b);
  }
  S.x[b] = path_x[k][S.p[b]]; S.y[b] = path_y[k][S.p[b]];
}
static void plunger(void) {
  if (S.pad & P_DOWN) { if (S.pull < 31) S.pull++; return; }
  if (!S.pull) return;
  for (int b = BALLS - 1; b >= 0; b--) if (S.kind[b] == RAIL && !S.path[b] && !S.p[b] && !vx(b)) { set_vx(b, S.pull * 40); sound(S_FLIP); }
  S.pull = 0;
}

/* ---- flippers ------------------------------------------------------------------------------------------------------------------ */
static void flippers(void) {
  bool rises[2];
  for (int i = 1; i >= 0; i--) {
    bool held = S.playing && (S.pad & (i ? P_A | P_B : P_LEFT));
    rises[i] = held && S.flip[i] < 2;
    if (rises[i]) { if (!S.flip[i]) sound(S_FLIP); S.flip[i]++; } else if (!held && S.flip[i]) S.flip[i]--;
  }
  for (int b = BALLS - 1; b >= 0; b--) {
    if (S.kind[b] != FREE) continue;
    int i = S.x[b] >= 112; u8 c = i ? FLIP_RIGHT_X - S.x[b] : S.x[b] - FLIP_LEFT_X, h = c < FLIP_COLS ? flip_height[S.flip[i] * FLIP_COLS + c] : 0;
    if (!h) { if (S.y[b] < 190) S.over[b] = 1; else if (S.y[b] >= 214) S.over[b] = 0; continue; }
    if (S.y[b] < h) { S.over[b] = 1; continue; }
    if (!S.over[b]) continue;                                      /* it is below: the flipper does not touch it */
    S.y[b] = h; S.ys[b] = 0;                                       /* the flipper's line has passed the ball, or the ball the line */
    if (rises[i]) {
      int v = (s16)(throw_xl[c] | throw_xh[c] << 8); set_vx(b, i ? -v : v); set_vy(b, (s16)(throw_yl[c] | throw_yh[c] << 8)); continue;
    }
    int v = vy(b); set_vy(b, v >= 0x0100 ? -(v >> 2) : 0);         /* a small hop, or it lies on it */
    int way = S.flip[i] == 0 ? 20 : S.flip[i] == 1 ? 0 : -20;      /* rolls to the tip, or to the pivot if the flipper is up */
    set_vx(b, vx(b) + (i ? -way : way));
  }
}

/* ---- rules ---------------------------------------------------------------------------------------------------------------------- */
static void serve(void) {
  for (int b = BALLS - 1; b >= 0; b--) if (!S.kind[b]) { enter_path(b, 0, 0); S.x[b] = path_x[0][0]; S.y[b] = path_y[0][0]; S.over[b] = S.still[b] = 0; return; }
}
static void rules(void) {
  if (!S.playing) { if (S.pad_new & P_START) { S.playing = 1; S.balls_left = 3; memset(S.score, 0, 4); serve(); } return; }
  if (S.pad_new & P_SELECT) serve();                               /* a second ball, to try things */
  for (int b = BALLS - 1; b >= 0; b--) {
    if (S.kind[b] != FREE) continue;
    if (S.y[b] >= 236) {
      S.kind[b] = NONE; if (S.kind[0] | S.kind[1]) continue;
      sound(S_LOST); if (--S.balls_left) serve(); else S.playing = 0;
      continue;
    }
    if (S.x[b] != S.lastx[b] || S.y[b] != S.lasty[b] || S.y[b] >= 190) { S.still[b] = 0; S.lastx[b] = S.x[b]; S.lasty[b] = S.y[b]; continue; }
    if (++S.still[b] < STUCK) continue;
    S.still[b] = 0; set_vy(b, -0x0180); u8 r = random_byte(); set_vx(b, r & 1 ? 0x100 : -0x100);      /* lies somewhere: throw it out */
  }
}
static void frame(u8 pad) {
  S.frame++; random_byte(); S.sound = 0;
  S.pad_new = pad & ~S.pad; S.pad = pad;
  plunger();
  for (int b = BALLS - 1; b >= 0; b--) if (S.kind[b] == FREE) fly(b); else if (S.kind[b] == RAIL) ride(b);
  flippers(); rules();
}
static void power_on(void) { memset(&S, 0, sizeof S); S.rng[0] = 0x51; S.rng[1] = 0x7E; }

static int check(void) {
  static char line[4096]; u8 want[sizeof S]; long n = 0; power_on();
  while (fgets(line, sizeof line, stdin)) {
    if (strncmp(line, "F ", 2)) continue;
    for (size_t i = 0; i < sizeof S; i++) { unsigned v; if (sscanf(line + 2 + i * 2, "%2x", &v) != 1) return printf("short line\n"), 1; want[i] = (u8)v; }
    frame(want[1]); n++;
    if (!memcmp(&S, want, sizeof S)) continue;
    printf("frame %ld differs (byte in the state: ROM/model):", n);
    for (size_t i = 0; i < sizeof S; i++) if (want[i] != ((u8 *)&S)[i]) printf(" %d:%02X/%02X", (int)i, want[i], ((u8 *)&S)[i]);
    printf("\n"); return 1;
  }
  printf("%ld frames, all the same; score %02d%02d%02d%02d\n", n, S.score[0], S.score[1], S.score[2], S.score[3]);
  return n == 0;
}
static void play(int games, int frames) {
  long lost = 0, free_frames = 0, thrown = 0, inside = 0, ramps = 0; static long at[30][32];
  for (int g = 0; g < games; g++) {
    power_on(); S.rng[0] = (u8)(g * 77 + 1); srand(g + 1);
    for (int f = 0; f < frames; f++) {
      u8 pad = !S.playing ? f & 8 ? P_START : 0 : 0; bool wait = false; int left = S.balls_left;
      for (int b = 0; b < BALLS; b++) {
        if (S.kind[b] == RAIL && !S.path[b] && !S.p[b] && !vx(b)) wait = true;
        if (S.kind[b] == FREE && S.y[b] >= 197 && S.y[b] < 222 && vy(b) >= 0 && rand() % 4) pad |= S.x[b] < 112 ? P_LEFT : P_A;
      }
      if (wait && S.pull < 26 + g % 6) pad |= P_DOWN;
      u8 was[2] = { S.still[0], S.still[1] }, kind[2] = { S.kind[0], S.kind[1] };
      frame(pad); lost += S.balls_left < left;
      for (int b = 0; b < BALLS; b++) {
        ramps += S.kind[b] == RAIL && kind[b] == FREE;
        if (S.kind[b] != FREE) continue;
        free_frames++; at[S.y[b] >> 3][S.x[b] >> 3]++; inside += S.y[b] < 236 && solid(S.x[b], S.y[b]) && !S.over[b]; thrown += was[b] == STUCK - 1 && !S.still[b];
      }
    }
  }
  printf("%ld balls lost, %.1f seconds each; thrown out %ld times; %ld frames in a wall; ramp %ld times; last score %02d%02d%02d%02d\n",
         lost, free_frames / 60.0 / (lost ? lost : 1), thrown, inside, ramps, S.score[0], S.score[1], S.score[2], S.score[3]);
  for (int y = 3; y < 30; y++) { for (int x = 0; x < 28; x++) putchar(" .:-=+*#%@"[at[y][x] == 0 ? 0 : at[y][x] * 400 / free_frames + 1 > 9 ? 9 : at[y][x] * 400 / free_frames + 1]); putchar('\n'); }
}
int main(int n, char **v) { if (n == 4 && !strcmp(v[1], "play")) { play(atoi(v[2]), atoi(v[3])); return 0; } return check(); }
