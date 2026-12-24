/* Compares the C with the ROM's own code, call by call. The game is played in tools/emu; whenever it enters a routine that
 * exists in C, both versions run from the same state and everything they leave behind is compared.
 *   referee calls  <seed> <frames> <variants> <mapfile>   real calls, and `variants` altered states made from each sample
 *   T=PlayFrame referee hybrid <seed> <frames>            play runs ON the C, next to one on the ROM; scratch is scrambled
 * Left out of the comparison, and why: the last 64 bytes of the stack page (the C has no stack; the rest of the page holds data), $01/$10/$11 (bank switching) and the scratch bytes
 * listed below, and those only if the ROM's version wrote them in this call; else they must be untouched like any other.
 * Evidence that nobody reads them: `hybrid` fills them with random values after every C call. */
#include "../../tools/emu/nes.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <unistd.h>
#include "game.h"
extern Nes N; extern u8 hook[], *trace_exec, *trace_write; extern int (*hook_fn)(u32);
extern u16 finish_at[4];
int nes_load(const char *), nes_frame(void), nes_call(u16, int), nes_finish(int); void nes_power(void), nes_time(int); u8 nes_rd(u16); void nes_wr(u16, u8); extern u32 trace_list[]; extern int trace_n; extern Write apu_log[]; extern int apu_n; u32 nes_prg_off(u16); const u8 *nes_prg(void);
enum { FRAME_END = 0xFA70, STACK = 0x1C0 /* from here to $1FF: return addresses; the bytes before are used as data */ };                                  /* the endless loop that waits for the next interrupt */
u8 ram[0x800]; const u8 *prg;

/* The C works on the same hardware as the ROM's code: the one in the interpreter. */
static bool ctrl_set, armed;
void hw_write(u16 reg, u8 v) { if (reg == 0x2000) ctrl_set = true; if (reg == 0xC001) armed = true; nes_wr(reg, v); }
u8 hw_read(u16 reg) { return nes_rd(reg); }
extern int flat_irq, by_rti; extern u64 irq_due; static int spent;
void hw_spend(int cycles) { if (armed && N.irq_enabled && ram[0x19] == 0xE2 && (spent += cycles) > 12000) { armed = false; Irq(); } }
void hw_irq_on(void) { if (N.irq_line) Irq(); }
void hw_idle(void) {}
void hw_waiting(void) {}

/* Parts that wait for later interrupts and end in another frame: the end of a ball, the pause menu, speech. Both versions
 * stop when they get there and are compared at that moment. */
enum { SPEECH = 0x8AE6 };
static u16 handed_over;

void __wrap_PlaySpeech(u8 state) { (void)state; handed_over = SPEECH; }     /* speech waits for later interrupts */
/* ---- the routines ---- */
#define X N.x
static void t_ub(void) { UpdateBalls(); }
static void t_ride(void) { RideRail(X, N.y); }
static void t_wall(void) { HitWallType(X, N.a); }
static void t_walk(void) { WalkBall(X); }
static void t_flip(void) { UpdateFlippers(); }
static void t_grav(void) { GravityStep(X); }
static void t_speed(void) { VelocityToSpeed(CurBall); }
static void t_a2v(void) { AngleToVelocity(X); }
static void t_rand(void) { N.a = NextRandom(); }
static void t_msg(void) { ShowMessage(N.y); }
static void t_s1(void) { AddScore(1, N.a); } static void t_s2(void) { AddScore(2, N.a); } static void t_s3(void) { AddScore(3, N.a); }
static void t_clr(void) { ClearFrameScore(); } static void t_bank(void) { BankFrameScore(); }
static void t_spin(void) { SpinSpinners(); }
static void t_down(void) { CameraDown(); } static void t_up(void) { CameraUp(); }
static void t_plunger(void) { UpdatePlunger(); }
static void t_frame(void) { PlayFrame(); } static void t_lamps(void) { UpdateLamps(); } static void t_dlamps(void) { DrawLamps(); } static void t_jack(void) { GrowJackpot(); }
static void t_drain(void) { DrainBall(X); }
static void t_resolve(void) { ResolveHit(X); } static void t_stuck(void) { FreeStuckBall(X); }
static void t_light(void) { HitLight(N.a, N.y); } static void t_gear(void) { HitGearTarget(N.a); }
static void t_next(void) { LightNextTarget(); }
static void t_nmi(void) { PlayNmi(); } static void t_pads(void) { ReadPads(); } static void t_flippers(void) { DrawFlippers(); } static void t_plung(void) { DrawPlunger(X); }
static void t_objs(void) { DrawObjects(X); } static void t_ballpic(void) { DrawBallPicture(); } static void t_mtext(void) { PickMessageText(); } static void t_disp(void) { DrawDisplay(); }
static void t_tiles(void) { LoadTiles(X, N.a); } static void t_pic(void) { N.x = PutPicture(X); } static void t_gl0(void) { LoadGlyphs(X, GLYPH_LOW); } static void t_gl1(void) { LoadGlyphs(X, GLYPH_HIGH); } static void t_gl2(void) { LoadGlyphs(X, GLYPH_BOTH); }
static void t_fade(void) { Fade(!(N.p & 1), X, N.y); } static void t_split(void) { SetSplits(); } static void t_scr(void) { StopAndClear(); } static void t_table(void) { PutTablePicture(); } static void t_wavy(void) { WavySplits(X); }
static void t_wipe(void) { ClearGameMemory(); } static void t_ctiles(void) { ClearTiles(); }
static void t_obj(void) { UpdateObjects(); } static void t_door(void) { OpenStageDoor(); } static void t_splat(void) { SplintersAt(X); }
static void t_tick(void) { SoundTick(); } static void t_tune(void) { StartTune(); } static void t_choose(void) { ChooseMusic(); } static void t_parts(void) { MovePictureParts(); }
static void t_int(void) { Nmi(); }
static bool stage(u8 s) { return (s >= 0x28 && s <= 0x2C) || (s >= 0x40 && s <= 0x54 && s != 0x4E && s != 0x46); }
static bool w_screen(void) { u8 s = N.ram[4]; return s > 4 && s < 0x80 && s != 0x46 && !stage(s); }
static bool w_quiet(void) { return N.ram[4] & 0x80; }
static bool w_stage(void) { return stage(N.ram[4]); }
static void t_free(void) { MarkFreeMove(X, N.ram[0x36]); }
enum { G_BALL = 1, G_X = 2, G_TYPE = 4, G_PATH = 8, G_LIGHT = 16, G_GEAR = 32, G_AMOUNT = 64, G_MSG = 128, REG_A = 256, G_HIT = 512, G_TILE = 1024, TO_FRAME_END = 4096, NO_VARY = 8192, G_DRAW = 16384, G_OBJ = 32768, G_PART = 65536, G_SCREEN = 1 << 17, G_STAGE = 1 << 18, TO_A299 = 2048 /* goes on into the code that draws it: compared up to there */ };
typedef struct { const char *name; int bank; u16 addr; void (*fn)(void); int gen; bool (*when)(void); long pass, fail, skip, changed, calls; } Test;
static Test tests[] = {
  { "UpdateBalls", 14, 0x94BC, t_ub, G_BALL }, { "WalkBall", 14, 0x8C7B, t_walk, G_BALL | G_X }, { "HitWallType", 1, 0xC097, t_wall, G_BALL | G_X | G_TYPE },
  { "RideRail", 0, 0xB5BA, t_ride, G_BALL | G_X | G_PATH }, { "ResolveHit", 0, 0xBFA7, t_resolve, G_BALL | G_X | G_HIT }, { "MarkFreeMove", 0, 0xBF2A, t_free, G_BALL | G_X | G_TILE },
  { "FreeStuckBall", 3, 0xD28C, t_stuck, G_BALL | G_X }, { "GravityStep", 1, 0xDA31, t_grav, G_BALL | G_X },
  { "VelocityToSpeed", 1, 0xC7A5, t_speed, G_BALL | G_X }, { "AngleToVelocity", 15, 0xEBE1, t_a2v, G_BALL | G_X }, { "NextRandom", 15, 0xFA3E, t_rand, G_BALL | REG_A },
  { "UpdateFlippers", 5, 0xC37A, t_flip, G_BALL }, { "CameraDown", 15, 0xF871, t_down, G_BALL }, { "CameraUp", 15, 0xF893, t_up, G_BALL },
  { "HitLight", 0, 0xB435, t_light, G_BALL | G_LIGHT }, { "HitGearTarget", 1, 0xC373, t_gear, G_BALL | G_GEAR }, { "LightNextTarget", 0, 0xBCD1, t_next, G_BALL },
  { "ShowMessage", 0, 0xB364, t_msg, G_BALL | G_MSG }, { "AddScore(1)", 15, 0xEC71, t_s1, G_BALL | G_AMOUNT }, { "AddScore(2)", 15, 0xEC5F, t_s2, G_BALL | G_AMOUNT },
  { "AddScore(3)", 15, 0xEC4D, t_s3, G_BALL | G_AMOUNT }, { "ClearFrameScore", 0, 0xAF9A, t_clr, G_BALL }, { "BankFrameScore", 0, 0xAFA5, t_bank, G_BALL },
  { "SpinSpinners", 3, 0xD145, t_spin, G_BALL }, { "DrainBall", 3, 0xD0B3, t_drain, G_BALL | G_X },
  { "ReadPads", 15, 0xF97B, t_pads, 0 }, { "DrawFlippers", 2, 0xABBE, t_flippers, G_BALL | G_DRAW }, { "DrawPlunger", 4, 0xA299, t_plung, G_DRAW }, { "DrawObjects", 12, 0xA071, t_objs, G_DRAW },
  { "DrawBallPicture", 12, 0xB120, t_ballpic, G_BALL | G_DRAW }, { "PickMessageText", 2, 0xA054, t_mtext, G_DRAW }, { "DrawDisplay", 4, 0xADF4, t_disp, G_DRAW },
  { "SoundTick", 6, 0xAAC9, t_tick, 0 }, { "StartTune", 6, 0xAA84, t_tune, NO_VARY }, { "ChooseMusic", 0, 0xA603, t_choose, 0 }, { "MovePictureParts", 2, 0xA234, t_parts, G_PART },
  { "UpdateObjects", 2, 0xAF6E, t_obj, G_BALL | G_OBJ }, { "OpenStageDoor", 3, 0xCCC2, t_door, G_BALL }, { "SplintersAt", 3, 0xC3B9, t_splat, 0 },
  { "LoadTiles", 15, 0xF9DE, t_tiles, NO_VARY }, { "PutPicture", 15, 0xFAB3, t_pic, NO_VARY }, { "LoadGlyphs low", 15, 0xF9EB, t_gl0, NO_VARY }, { "LoadGlyphs high", 15, 0xF9F2, t_gl1, NO_VARY }, { "LoadGlyphs both", 15, 0xF9F9, t_gl2, NO_VARY },
  { "Fade", 0, 0xB0A8, t_fade, NO_VARY }, { "SetSplits", 14, 0x99EE, t_split, G_BALL }, { "StopAndClear", 0, 0xA882, t_scr, NO_VARY }, { "PutTablePicture", 2, 0xA6C7, t_table, NO_VARY }, { "WavySplits", 15, 0xFC5F, t_wavy, NO_VARY },
  { "ClearGameMemory", 15, 0xF9B2, t_wipe, NO_VARY }, { "ClearTiles", 15, 0xFABA, t_ctiles, NO_VARY },
  { "Nmi, screens", 15, 0xFF4F, t_int, G_SCREEN | TO_FRAME_END, w_screen }, { "Nmi, no picture", 15, 0xFF4F, t_int, NO_VARY /* comes back with an RTI */, w_quiet }, { "Nmi, stages", 15, 0xFF4F, t_int, G_STAGE | TO_FRAME_END, w_stage },
  { "PlayNmi", 14, 0x8704, t_nmi, G_BALL | G_DRAW | G_OBJ | TO_FRAME_END }, { "UpdatePlunger", 4, 0xA216, t_plunger, G_BALL | TO_A299 },
  { "PlayFrame", 1, 0xD35D, t_frame, G_BALL | TO_FRAME_END }, { "UpdateLamps", 3, 0xD586, t_lamps, G_BALL }, { "DrawLamps", 3, 0xDB42, t_dlamps, G_BALL }, { "GrowJackpot", 0, 0xAFD7, t_jack, G_BALL },
};
enum { NT = sizeof tests / sizeof *tests };
static u32 off(const Test *t) { return (u32)t->bank << 13 | (t->addr & 0x1FFF); }
static const u16 scratch[] = { 0x01, 0x10, 0x11, 0x2C, 0x2D, 0x2E, 0x2F, 0x30, 0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x37, 0x3A, 0x3B, 0x26, 0x27, 0x28, 0x29, 0x2A, 0x2B, 0x3E, 0x3F, 0x40, 0x41, 0x45, 0x46, 0x186, 0x187 /* left over from the PHPs of that routine */, 0x52 /* the original keeps its stack pointer there while it makes the ball's masks */ };
enum { NS = sizeof scratch / sizeof *scratch };
static u8 is_scratch[0x800], wrote[0x800];    /* wrote: by the ROM's version of the call under test */
static bool ignored(int i) { return (i >= STACK && i < 0x200) || (is_scratch[i] && (wrote[i] || ((i == 0x186 || i == 0x187) && wrote[0x52]))); }

static u32 rs = 1; static u32 rnd(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs; }
static int R(int n) { return (int)(rnd() % (u32)n); }
static u8 rail_len(int path) { u8 n = rom8(0, 0xBB04 + path); return n ? n : 1; }          /* read from the player's ROM */
/* a state the game could be in, more or less: every byte the routines branch on takes values the game itself uses */
static void vary_screen(u8 *r) {
  static const u8 pad[] = { 0, 0, 1, 2, 4, 8, 0x10, 0x80 };
  N.pad[0] = R(3) ? pad[R(8)] : R(256); if (R(2)) r[0x0C] = 0;
  r[0x0B] = R(256); if (R(2)) r[0x17] = 1 + R(R(2) ? 3 : 200);
  switch (r[4]) {
    case 0x30: r[0x5C] = R(5); if (R(2)) r[0x62] = R(r[0x5C] + 1); else { r[0x62] = 0x80 | r[0x5C]; r[0x63] = R(3) ? R(100) : 0; r[0x64] = R(3) ? 0 : R(4); r[0x3AF] = R(2) * 7; } r[0x5B] = R(3) == 0; r[0xC4] = R(3) ? r[0xC4] : 0xFF; r[0xE7] = R(2) * R(70); r[0x564] = 1 + R(69); break;
    case 0x3A: r[0x16] &= 7; break;
    case 0x24: r[0x60] = R(4); r[0x61] = R(28); break;
  }
}
/* the bonus stages: shots, balls, cars, the clock and the act get other values that they can have */
static void vary_stage(u8 *r) {
  static const u8 pad[] = { 0, 1, 2, 0x80, 0x81, 0x82, 0x10, 0x40 };
  N.pad[0] = R(3) ? pad[R(8)] : R(256) & 0xEF; if (R(2)) r[0x0B] = R(256);
  if (r[4] == 0x2A && R(3) == 0) { for (int i = 0; i < 4; i++) r[0x427 + i] = R(3) ? 0 : R(10); r[0x437] = R(3); r[0x430] = R(256); r[0x431] = R(9); r[0x97] = 1 + R(9); return; }
  if (r[4] == 0x52 && R(3) == 0) { r[0x678] = "\xFF\0\1\2"[R(4)]; r[0x49D] = R(2); return; }
  if (r[4] != 0x48) return;
  int race = r[0x6AD] & 0x80;
  if (R(8) == 0) { r[0x6A5] = R(9); r[0x6A6] = R(9); r[0x6A3] = R(256); r[0x6A4] = R(256); r[0x6AB] = 1 + R(0x60); r[0x6AC] = R(3) ? 0xFF : 0; return; }
  if (R(4) == 0) r[0x6A5] = 8;
  if (R(6) == 0) { r[0x7B2] = R(6); r[0x7B0] = R(3) * R(50); r[0x7B1] = R(256); r[0x7AF] = R(2) * R(0x51); r[0x6A2] = R(2) * R(9); r[0xFC] = R(2); r[0x3AF] = R(2) * R(256); r[0x38] = r[0x38]; r[0x698] = R(0x40);
    r[0x3D8] = R(4); r[0x418] = R(3) * R(40); r[0x69A] = R(2) ? 0xFF : 0; for (int i = 0; i < 4; i++) r[0x7B4 + i] = R(2) * R(10); }
  if (R(3) == 0) { r[0x7AC] = R(0x60); r[0x7AD] = R(256); r[0x7AE] = R(3) ? R(12) : 0xFF; r[0x699] = R(3) ? R(12) : 0xFF; r[0x6A1] = R(2) ? 0xFF : R(2) | R(2) << 7; r[0x7BA] = 1 + R(0x1E); r[0x7AF] = R(4) ? r[0x7AF] : R(4); }
  int n = race ? r[0xD0] : 12;
  for (int i = 0; i < n; i++) {
    if (R(3)) continue;
    if (race) r[0x3FE + i] = R(8) ? 2 : R(4);
    r[0x7A0 + i] = R(8) ? R(2) : 0xFF; r[0x740 + i] = 0x48 + R(0x70); r[0x74C + i] = R(256); r[0x758 + i] = R(3) ? R(0xC0) : 0x90 + R(0x30); r[0x764 + i] = R(256);
    { int v = R(4) ? R(0x300) : R(0x20); r[0x770 + i] = v; r[0x77C + i] = v >> 8; v = R(0x500); r[0x788 + i] = v; r[0x794 + i] = v >> 8; }
    r[0x68B + i] = R(6) ? R(2) : 0x81;
    if (race) { r[0x404 + i] = R(3) ? R(0x98) : 0; r[0x415 + i] = R(4) ? 0 : R(6); r[0x401 + i] = R(0x17); r[0x40E + i] = R(3) ? 0 : R(20); } else { r[0x3B7 + i] = R(3) ? 0 : R(3); }
  }
  if (race && R(2)) {
    if (R(4) == 0) { r[0x413] = R(6); r[0x414] = R(6); r[0x411] = R(4); r[0x412] = R(4); }
    for (int c = 0; c < 4; c++) if (R(3) == 0) {
      r[0x3CE + c] = R(256); r[0x40A + c] = R(3) ? 0 : R(0x64); r[0x3CA + c] = R(256); r[0x3DE + c] = R(256); if (R(4) == 0) r[0x3F2 + c] = R(11);
      if (R(3) == 0 && c) { r[0x3B7 + c] = r[0x3B7] + R(16) - 8; r[0x3BC + c] = r[0x3BC] + R(16) - 8; }
    }
    if (R(4) == 0) { r[0x458] = R(0x33); r[0x457] = R(7); }
    if (R(4) == 0) for (int i = 0; i < 8; i++) { r[0x445 + i] = R(2) * R(0x14); r[0x44D + i] = 1 + R(2); }
  }
}
static void vary(const Test *t) {
  u8 *r = N.ram; int b;
  if (t->gen & G_STAGE) { vary_stage(r); return; }
  if (t->gen & G_SCREEN) { vary_screen(r); return; }
  for (b = 0; b < 3; b++) {
    if (R(4) == 0) continue;
#define F(a, v) r[(a) + b] = (u8)(v)
    F(0x408, R(5) == 0); F(0x3D5, R(12) ? 1 : 2); F(0x3D2, r[0x3D5 + b] == 2 ? R(0x20) : R(256)); F(0x3C3, 0x2C + R(0x98)); F(0x3C0, R(256)); F(0x3CF, R(256));
    F(0x3B7, R(2)); F(0x3C6, R(2)); F(0x3BD, R(5)); F(0x3BA, r[0x3BD + b] == 4 ? 0 : R(256)); F(0x3CC, R(6)); F(0x3C9, r[0x3CC + b] == 5 ? 0 : R(256));
    if (R(4) == 0) { F(0x3BD, 0); F(0x3CC, 0); }
    F(0x3E4, R(256)); F(0x3E7, R(3) ? R(0xA0) : R(256)); F(0x435, R(4) != 0); F(0x438, R(2)); F(0xF6, R(3) ? 0 : R(20)); F(0x3B3, R(5)); F(0x44A, R(3)); F(0xA4, R(6) ? R(40) : 50 + R(10)); F(0x645, R(3));
    F(0x3ED, 1); F(0x3F0, 1); F(0x3F3, 0xFF); F(0x3F6, 1); F(0x405, 1); F(0x447, 0xFF); F(0x799, 0xFF); F(0x792, 0xFF); F(0x43E, 0xFF); F(0x42F, 0xFF); F(0x7A2, 0xFF); F(0x79C, 0xFF); F(0x57F, 0xFF); F(0x6F3, 0xFF);
    int path = R(3) ? -1 : R(14);
    switch (path) { case 0: case 1: case 2: case 3: case 4: F(0x3F3, path); break; case 5: F(0x3F6, 0); break; case 6: F(0x405, 0); break; case 7: F(0x3ED, 0); break; case 8: F(0x3F0, 0); break;
      case 9: case 10: case 11: F(0x447, path - 9); break; case 12: F(0x799, 0); break; case 13: F(0x799, 2); break; case -1: if (R(12) == 0) F(0x799, R(2) ? 1 : 3); else if (R(16) == 0) { F(0x42F, R(3)); F(0x432, 1 + R(0x34)); } break; }
    if (path >= 0) { F(0x3FC, R(4) ? R(rail_len(path) + 1) : rail_len(path) - R(2) * (rail_len(path) > 1)); }
    F(0x3F9, R(256));
    { int v = R(3) ? R(0x400) : -R(0x300); F(0x3FF, v); F(0x402, v >> 8); }
    F(0x44D, R(3) ? R(31) : 0); F(0x444, R(2)); F(0x40E, r[0x3C0 + b]); F(0x411, r[0x3C3 + b] + R(5) - 2); F(0x414, R(256)); F(0x417, r[0x3D2 + b]); F(0x41A, r[0x3D5 + b]);
    F(0x9E, R(2) ? r[0x3C3 + b] : R(256)); F(0xA1, R(2) ? r[0x3D2 + b] : R(256));
    F(0x41D, R(256)); F(0x420, r[0x3C3 + b] + R(3) - 1); F(0x423, R(256)); F(0x426, r[0x3D2 + b]); F(0x429, r[0x3D5 + b]); F(0x42C, R(R(2) ? 0x60 : 0xF0)); F(0x441, 1); F(0x40B, R(3) - 1);
    F(0x5E, R(12) ? R(6) : 0xFF); F(0xAD, R(8)); F(0x573, R(16)); F(0x576, R(256)); { int v = R(4) ? R(0x600) - 0x300 : R(0x50) - 0x28; F(0x57C, v); F(0x579, v >> 8); }
    F(5, R(256));
  }
  static const u8 obj[] = { 0, 0x12, 0x1A, 0x1B, 0x1C, 0x1F, 0x22, 0x24, 0x25, 0x2B }; static const u8 holes[] = { 0xFF, 0, 1 };
  if (R(2)) { r[0xAC] = R(11); r[0xA7] = holes[R(3)]; r[0x67D] = R(2) ? 0 : obj[R(10)]; r[0x681] = R(2); r[0x69F] = R(3) ? 0 : R(256); r[0xE8] = R(2) ? 0 : R(2) ? 0x80 : 1; r[0x9B] = R(2) ? 0 : R(256); r[0xD1] = R(2); r[0xE6] = R(2); }
  if (R(2)) { r[0x87] = R(2) * R(30); r[0x88] = R(2) * R(30); r[0x89] = R(2) * R(30); r[0x8A] = R(2) * R(30); r[0xFF] = R(2) * R(16); r[0xD9] = R(2); r[0xCC] = R(2); r[0xEB] = R(2) * R(60); r[0xEC] = R(2); r[0xF2] = R(2); r[0x568] = R(3) ? 0x40 + R(0x60) : 0; r[0x569] = R(3) ? 0x40 + R(0x60) : 0; r[0xEA] = R(6); r[0xAB] = R(6); }
  if (R(2)) { r[0x92] = R(5) - 1; r[0x94] = R(5); r[0xB3] = R(6); r[0x0B] = R(256); r[0x0C] = R(256); r[0x0D] = R(256); r[0xF5] = R(20) ? 0xFF : 0xFF; r[0xB2] = R(2); r[0xB6] = R(2); r[0xB7] = R(2); r[0xB1] = R(2); r[0xBA] = R(4); r[0xFD] = R(2); r[0x5C] = R(5); r[0x564] = R(70); r[0x565] = R(6); r[0x566] = R(9); r[0x56A] = R(3); r[0x56F] = R(4); r[0x570] = R(4); r[0x56D] = R(5) - 1; r[0xD0] = R(8) == 0; }
  if (R(2)) { r[0x47] = R(256); r[0x48] = r[0x47] < 0x6C ? 0 : R(2) * 0; r[0x47] = 8 + R(0x65); r[0x8B] = R(8) == 0; r[0x85] = R(8) == 0; r[0x7B] = R(38); r[0x9C] = R(3); r[0x9D] = R(3); r[0xDF] = R(2); r[0xE0] = R(64); r[0x46C] = R(0x5A); r[0x9A] = R(12) * 2; r[0x79] = "\xE5\xF2\xE9\xF1"[R(4)]; r[0x4C] = R(4); r[0xB0] = R(2); r[0x05D6] = R(2); }
  if (R(2)) for (int i = 0; i < 4; i++) { r[0x47D + i] = R(3) ? 0 : R(100); r[0x600 + i] = R(20) ? R(100) : 99; r[0x1C + i] = R(100); }
  if (R(2)) for (int i = 0; i < 2; i++) { r[0x63E + i] = R(2) ? 0xFF : R(30); r[0x640 + i] = 1 + R(30); r[0xC2 + i] = R(2); }
  if (R(2)) { r[0x04] = t->gen & TO_FRAME_END && R(12) == 0 ? 4 : 0; r[0xDE] = R(8); r[0xD7] = R(2) ? 0xFF : R(4); r[0xD8] = R(2) ? 0xFF : R(4); r[0x3B2] = R(2) * R(40); r[0x8D] = R(3) ? 0 : R(20); r[0x42] = R(8) ? R(64) * 4 : 0;
    r[0x56E] = R(32); r[0x582] = 1 + R(3); r[0x583] = 1 + R(6); r[0xE4] = R(3) ? 0 : R(16); r[0x0D] &= R(4) ? 0xEF : 0xFF; r[0x84] = R(2) * R(9); r[0x567] = R(3) ? 0xFF : R(0x60); r[0x91] = R(5) - 2; r[0x93] = R(3) ? R(60) : 0; r[0x95] = R(9); if (R(4) == 0) r[0x94] = R(9); }
  if (R(3) == 0) { static const u8 m[] = { 6, 7, 0x11, 0x12, 0x16, 0x17, 0x0C, 0 }; r[0x7B] = m[R(8)]; r[0x7C] = R(3) ? 1 + R(12) : 0; r[0xD4] = R(2); if (R(2)) r[0xAC] = 3; }
  if (t->gen & TO_FRAME_END || t->fn == t_lamps) {
    if (R(2)) N.pad[0] = (int)(R(256) & (R(3) ? 0xEF : 0xFF));
    if (R(12) == 0) { r[0x8B] = 1; r[0x0B] |= 1; r[0x04] = 0; r[0xFD] = R(2); r[0xEA] = R(6); }                            /* a ball ends */
    if (R(3) == 0) r[0x0D] = R(4) ? R(256) & 0xEF : R(256);                        /* buttons just pressed: nudging */
    if (R(4) == 0) { r[0xCF] = 0xFF; r[0xD1] = 1; r[0xD0] = 0; r[0x04] = 0; r[0xC4] = R(256); r[0xF9] = R(3) ? R(128) : 0; }          /* bonus stages */
    if (R(6) == 0) { r[0x96] = R(3); r[0xB0] = R(3); r[0x1A] = R(8); }              /* speech */
    if (R(6) == 0) { r[0xE4] = R(16); r[0x0C] |= R(2) * 0x10; r[0x04] = 0; }        /* pause */
    if (R(8) == 0) { for (int i = 0; i < 3; i++) if (R(2)) { r[0x3F6 + i] = 0; r[0x3FC + i] = R(2) * R(20); r[0x408 + i] = 0; } r[0x73] = r[0x74] = 0; r[0x67D] = 0x30 + R(3); r[0x679] = 0xF6 + R(10); r[0x0C] &= 0x7F; }
  }
  if (t->fn == t_light && R(4) == 0) { r[0xAC] = R(2) ? 4 : 2; r[0xBA] = 1; for (int i = 0; i < 3; i++) r[0x0AD + i] = 7 & ~(R(2) << R(3)); }
  if (t->gen & G_DRAW) {
    static const u8 list[] = { 0, 0x40, 0x80, 0xF8, 0xEC, 4 };
    r[0x42] = R(5) ? R(64) * 4 : list[R(6)]; r[0x43] = R(2) ? 0xF8 : 0x90; if (R(2)) { r[0x39] = R(0xF0); r[0x38] = R(256); }
    if (R(2)) for (int i = 0; i < 16; i++) { r[0x7D5 + i] = R(2) * R(256); r[0x7C5 + i] = R(256); r[0x1B0 + i] = R(256); r[0x6B9 + i] = R(256); r[0x6C9 + i] = R(256); r[0x140 + i] = R(256); r[0x150 + i] = R(256); r[0x160 + i] = R(256); r[0x170 + i] = R(256); }
    for (int i = 0; i < 3; i++) { r[0xDA + i] = R(3) ? 0 : R(20); if (R(4) == 0) r[0x5E + i] = 0xF0 | R(16); }
    if (R(2)) for (int i = 0; i < 2; i++) r[0xC2 + i] = R(2) ? 0 : R(3) ? 1 + R(0x21) : 0xFF;
    if (R(2)) for (int i = 0; i < 8; i++) { r[0x648 + i] = R(3) ? R(0xAB) : 0x90 + R(13); r[0x650 + i] = R(256); r[0x658 + i] = R(256); r[0x660 + i] = R(4) * 0x40; r[0x668 + i] = R(4); r[0x7BD + i] = R(2) * 0x40; r[0x680] = R(5) * 2; }
    if (R(8) == 0) { int k = R(4); r[0x67B + k] = 0x15; r[0x67F + k] = R(20); }
    if (R(2)) { static const u16 by[] = { 0x792, 0x43E, 0x79C, 0x57F, 0x7A2, 0x42F }; int k = R(6); r[by[k] + R(3)] = k < 2 ? R(4) : k == 5 ? R(3) : R(0x40); r[0x67D] = R(3) ? 0x22 : 0x1F; r[0x675] = R(2) ? 0x78 : R(256); r[0x689] = R(256); }
    if (R(2)) { r[0xA9] = R(3) ? 0 : R(8) + (R(3) == 0) * 0x80; r[0xAA] = R(4); r[0x7C] = R(256); r[0xCD] = R(3) ? r[0x7B] : R(38); r[0xCE] = R(3) ? 0 : R(6); r[0xBB] = R(7); r[0xF5] = R(4) ? 0xFF : R(3); r[0x44D + R(3)] = R(256); }
    if (R(2)) { r[0xC4] = R(3) ? R(128) : 0x80 | R(5) << 4; r[0xD1] = R(2); r[0xE6] = R(3); static const u8 k[] = { 0x1C, 0x1F, 0, 5 }; r[0x67D] = k[R(4)]; r[0x679] = R(256); r[0x675] = R(256); r[0xFB] = R(3) ? 0 : R(256); }
    if (R(3) == 0) { r[0x7B] = 0x1C + R(4); r[0x7B2] = R(3) ? R(8) : 0xFF; r[0x6AD] = R(2) ? 0 : R(2) ? 0xFF : 1; r[0x7AF] = R(0x51); r[0x7B0] = R(R(2) ? 100 : 11); r[0x3D8] = R(12); if (R(2)) r[0x38] = 0x38; }
    if (R(3) == 0) { r[0xBC] = R(3) ? 0xFF : 0x12 + R(2) * 2; r[0xF1] = R(2) * 0x80; r[0xBE] = R(3); r[0xBD] = R(16) * 16; r[0xC0] = 0x10; r[0xF3] = R(0x40); }
  }
  if (t->fn == t_choose) { r[0x7B] = R(3) ? R(38) : 0x16 + R(2); r[0x8B] = R(2); r[0xE2] = R(2) ? 0xFF : R(3); r[0xAC] = R(11); }
  if (t->gen & (G_PART | TO_FRAME_END) && R(3)) {
    int k = R(30); if (R(2)) r[0xBC] = R(4) ? 0x80 | k << 1 : 0xFF;
    else { r[0xBC] = (u8)(k << 1); int f = prg[2 << 13 | (0x349 + 2 * k)] | prg[2 << 13 | (0x34A + 2 * k)] << 8, c = prg[2 << 13 | (0x3C1 + k)], d = R(c ? c : 1); f += d * (k == 9 ? 10 : k == 10 ? -10 : 16); r[0xBD] = (u8)f; r[0xBE] = (u8)(f >> 8); r[0xC1] = (u8)(c - d); r[0xF1] = R(2) * 0x80; r[0xC0] = 0x10 + R(8); r[0xBF] = R(16) * 16; r[0xF3] = R(0x40); if (k == 8 && R(2)) r[0xC1] = 0x11; }
  }
  if (t->fn == t_tick && R(2)) { int e = 2 + R(0x56); r[0x522 + 4 * R(4)] = (u8)e; r[0x1A] = R(8); }
  if (t->gen & G_OBJ) {
    static const u8 pic[] = { 0xFF, 0xFF, 0xFF, 0x18, 0x92, 0 }, what[] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 0x0B, 0x0D, 0x13, 0x18, 0x19, 0x1C, 0x1D };
    if (R(3)) for (int i = 0; i < 4; i++) {
      static const u8 last[] = { 0, 0, 1, 0x14, 0x15 };
      u8 k = r[0x67B + i] = i == 3 ? last[R(5)] : R(3) ? 1 + R(0x38) : 0;
      r[0x673 + i] = R(3) ? 0x40 + R(0x80) : R(2) ? 0x78 : R(256); r[0x677 + i] = R(3) ? R(256) : R(2) ? 0x70 + R(0x10) : 0xF0 + R(16); r[0x67F + i] = k == 1 ? (R(2) ? 0xFF : R(3)) : k >= 0x2C && k < 0x30 ? R(0x40) : R(R(2) ? 0x14 : 0x80); if (k == 4 || k == 7) r[0x67F + i] = 0x4D + R(5);
      r[0x683 + i] = k == 1 || k == 8 || k == 10 ? 0 : k == 13 || k == 15 ? R(3) : k == 0x25 || k == 0x24 ? R(2) : k == 0x17 ? R(16) : k == 0x2C || k == 0x2D ? 1 + R(4) : R(3) ? R(4) : R(256);
      r[0x687 + i] = k == 1 ? 7 + R(2) : k == 8 ? R(7) : k == 10 ? 10 + R(2) : k == 0x17 ? (R(2) ? 0 : 0xFF) : k == 0x2C ? R(17) : R(3) ? R(4) : R(256);
      r[0x69D + i] = R(256); r[0x6A1 + i] = R(3) ? 1 + R(3) : R(256); r[0x6A5 + i] = R(256); r[0x6A9 + i] = R(256); r[0x6AD + i] = R(2) ? 0xFF : R(3); static const u8 to[] = { 2, 5, 8, 9, 10, 11, 13, 0x12 }; r[0x6B1 + i] = to[R(8)]; r[0x6B5 + i] = 1 + R(0x1B);
      r[0x795 + i] = R(2) ? 0xA0 : R(3); r[0x79F + i] = R(2) ? 0xFF : R(3);
      if (R(2) && i < 3) { int m = R(3); r[0x408 + m] = 0; r[0x670 + m] = 0; int y = 0x100 + r[0x677 + i] - 0x17 + R(24) - 12; r[0x3D2 + m] = (u8)y; r[0x3D5 + m] = (u8)(y >> 8); r[0x3DB + m] = r[0x673 + i] + R(24) - 12; r[0x3C3 + m] = R(2) ? r[0x3DB + m] : r[0x673 + i] + R(40) - 20; if (r[0x3C3 + m] < 0x2C || r[0x3C3 + m] > 0xC3) r[0x3C3 + m] = 0x2C + R(0x98); /* the table is not wider */ }
    }
    if (R(2)) { r[0xD2] = R(3) ? 0 : R(2) ? 0xFF : R(5); r[0xBC] = pic[R(6)]; r[0xF4] = R(4) == 0; r[0xC8] = R(2) ? 0xFF : 2; r[0xC7] = what[R(16)]; r[0xC6] = R(2) ? r[0xC7] * 2 : 0xFF; r[0xCF] = R(2) ? 0xFF : what[R(16)]; r[0xF0] = R(4) != 0; r[0xED] = R(24) * 2; r[0xEE] = R(8); r[0xF9] = 1 + R(4); r[0xFB] = R(6) == 0; r[0xE2] = R(3); r[0xD3] = R(3) ? 0 : R(31); r[0xEF] = R(7) * 4; }
    if (R(3) == 0) { r[0x67B] = r[0x67C] = r[0x67D] = 0; r[0xBC] = 0xFF; r[0xF4] = 0; if (R(2)) r[0x0B] &= 0xC3; if (R(2)) r[7] &= 0xF3; }
    if (R(4) == 0) for (int i = 0; i < 3; i++) r[0x408 + i] = 1;
    r[0xE6] = R(5); r[0xD0] = R(2);
    /* The step of an animation picks a picture without a check. Steps a thing cannot have lead behind the tables, to pictures that
     * are made of whatever lies in memory (return addresses too), so each thing gets a step that it can have. */
    static const u8 steps[0x39] = { 0, 0, 0, 16, 0x80, 0, 16, 0x80, 16, 16, 0x61, 16, 16, 12, 12, 0x60, 20, 0, 20, 16, 5, 2, 2, 0, 32, 32, 1, 32, 32, 0, 0, 0, 0, 0x30, 1, 0, 0x20, 0x1C, 0x1C, 0, 16, 16, 16, 0, 0x40, 0x2E, 0x40, 0x40, 0, 6, 0, 10, 0, 0, 0x22, 0x22, 0 };
    for (int i = 0; i < 4; i++) { u8 k = r[0x67B + i]; if (steps[k]) r[0x67F + i] %= steps[k]; if (k == 0x33) r[0x677 + i] = 0x20 + R(0x82); if (k == 0x23) r[0x677 + i] = 0x78 + R(0x4E); if (k == 0x11) r[0x6B5 + i] = 1 + R(0x1B); }
    /* picture 6 (the rocket's lid) takes its view from place 1, where the thing always is; the prize is a number from 0 to 4 */
    for (int i = 0; i < 4; i += 1 + !i) if (r[0x67B + i] == 0x23) r[0x67B + i] = 0;
    if (r[0x67C] != 0x23) for (int i = 0; i < 8; i++) if (r[0x648 + i] == 6) r[0x648 + i] = 5;
    r[0xF9] %= 5; for (int i = 0; i < 4; i++) if (r[0x67B + i] >= 0x2C && r[0x67B + i] < 0x30 && !r[0xF9]) r[0xF9] = 1 + R(4);
    /* each stage has its own things (the shade in $3A is only computed by them) */
    for (int i = 0; i < 4; i++) { u8 k = r[0x67B + i]; if (k == 0x22) r[0xE6] = 0; else if (k == 0x20) r[0xE6] = 1; else if (k == 0x33) r[0xE6] = 3; else if (k == 0x37) r[0xE6] = 4; }
    if (R(2)) { r[0x94] = R(8); r[0x95] = R(8); } if (R(2)) r[0xC4] = R(256); if (R(3) == 0) r[0x5E + R(3)] = 0xFF; for (int i = 0; i < 3; i++) r[0x43B + i] = R(9);
   }
   b = R(3);
  if (t->gen & G_X) { N.x = b; r[0x51] = b; r[0x408 + b] = 0; }
  /* balls close to each other, sometimes while a third one flies in a kickout */
  if (t->fn == t_ub && R(40) == 0) { r[0xF5] = b; r[0x408 + b] = 0; r[0x44D + b] = R(4); }     /* held by the saver, or taken by an object */
  else if (t->fn == t_ub && R(40) == 0) { static const u16 by[] = { 0x792, 0x43E, 0x79C, 0x57F, 0x6F3, 0x7A2 }; r[by[R(6)] + b] = R(3); r[0x408 + b] = 0; r[0x67B + R(3)] = R(3) ? 8 + 2 * R(2) : R(12); }
  if (t->fn == t_ub && R(3) == 0) {
    r[0x0A] |= 1; int c = (b + 1) % 3;
    for (int i = 0; i < 2; i++) { int k = i ? c : b; r[0x408 + k] = 0; r[0x3ED + k] = r[0x3F0 + k] = r[0x3F6 + k] = r[0x405 + k] = 1; r[0x3F3 + k] = r[0x447 + k] = r[0x799 + k] = r[0x42F + k] = 0xFF; }
    r[0x3C3 + c] = r[0x3C3 + b] + R(17) - 8; r[0x3D2 + c] = r[0x3D2 + b] + R(17) - 8; r[0x3D5 + c] = r[0x3D5 + b];
    if (R(2)) { int k = (b + 2) % 3; r[0x408 + k] = 0; r[0x799 + k] = R(2) ? 1 : 3; r[0x3C3 + k] = 0x40 + R(0x90); } else if (R(2)) r[0x408 + (b + 2) % 3] = 1;
  }
  if (t->fn == t_ub && R(3) == 0) for (int i = 0; i < 3; i++) if (R(2)) {       /* near the lights and the gear targets */
    r[0x408 + i] = 0; r[0x3D5 + i] = 1; r[0x3C3 + i] = R(2) ? 0x40 + R(16) : 0xB0 + R(16); r[0x3D2 + i] = R(3) ? 0x80 + R(0x48) : 0x40 + R(0x70); r[0x566] = R(9); r[0x565] = R(6);
    r[0x3ED + i] = r[0x3F0 + i] = r[0x3F6 + i] = r[0x405 + i] = 1; r[0x3F3 + i] = r[0x447 + i] = r[0x799 + i] = r[0x42F + i] = 0xFF;
  }
  /* tiles $9C and $9E lead to wall type $27, which is a table of 8 x 8 pixels at x = $74; the map never uses them */
  if (t->gen & G_HIT && (r[0x42C + b] == 0x9C || r[0x42C + b] == 0x9E)) { r[0x3C3 + b] = 0x74 + R(8); r[0x3D2 + b] = 0xE0 + R(8); }
  if (t->gen & G_TYPE) { N.a = R(0x60); r[0x441 + b] = 0; r[0x77] = 0x74 + R(8); r[0x78] = R(4) ? 0x80 + R(8) : R(256); if (N.a == 0x27) r[0x78] = R(8) * 32 + R(8); if (N.a > 0x55 && R(2)) r[0x3D2 + b] = 0xD0 + R(0x20); if ((N.a == 0x19 || N.a == 0x45) && R(3)) { r[0x3D2 + b] = 0xE4; r[0x3C3 + b] = N.a == 0x19 ? 0x58 : 0x97; r[0x411 + b] = r[0x3C3 + b] + R(3) - 1; } }
  if (t->gen & G_PATH) { N.y = R(14); r[0x3FC + b] = R(3) ? R(rail_len(N.y) + 1) : rail_len(N.y); 
    if (N.y == 0) {                                            /* just before a lock hole or the end of the row */
      if (R(2)) { r[0xD1] = 1; r[0x3C3 + b] = 0x50 + R(0x50); r[0xA7] = holes[R(3)]; r[0xAC] = R(11); r[0x3FC + b] = prg[0x1C84 + R(3)] - R(3); r[0x402 + b] = R(3); r[0x5C] = R(4); r[0xB1] = R(2); r[0xFD] = R(2); r[0xBA] = R(4); } }
    if (N.y == 9 || N.y == 10) for (int i = 0; i < 3; i++) if (i != b && R(3) == 0) { r[0x408 + i] = 0; r[0x447 + i] = 1; }
    if (N.y == 10) { r[0x56A] = 1; r[0xB7] = 1; }
    if ((N.y == 7 || N.y == 8) && R(3) == 0) { r[0x67D] = 0x12; r[0x681] = R(4) != 0; r[0x69F] = R(3) ? 0 : R(256); r[0x3ED + b] = N.y != 7 || R(4) == 0; r[0x3F0 + b] = N.y != 8 || R(4) == 0; r[0xE8] = R(256); r[0x3FC + b] = R(3); r[0x3FF + b] = R(256); r[0x402 + b] = 0xFC + R(4); }
  }
  if (t->gen & TO_A299) { r[0x9A] = 0; int pull = R(24); r[0x73] = R(3) ? pull : R(7); r[0x74] = R(3) ? pull : 0; for (int i = 0; i < 3; i++) if (R(2)) { r[0x3F6 + i] = 0; r[0x3FC + i] = 0; r[0x3F9 + i] = 0; } }
  if (t->gen & G_LIGHT) { N.a = 1 + R(6); N.y = R(3); }
  if (t->gen & G_GEAR) N.a = R(6) | R(6) << 4;
  if (t->gen & G_AMOUNT) { N.a = R(100); if (R(4) == 0) r[0x47D] = r[0x47E] = r[0x47F] = r[0x480] = 99; }
  if (t->gen & G_MSG) N.y = R(38);
  if (t->gen & G_TILE) { static const u8 tl[] = { 0x23, 0x25, 0x5D, 0x5E, 0 }; r[0x36] = tl[R(5)]; }
}

/* The list of sound effect $1C lies in memory at $0066, where other things lie too. In altered states it can hold a command beyond the table
 * (6:ADCA, $00-$18), or lead away from there, to the sound part's own scratch
 * bytes for example: then there is nothing to compare. Real calls are always compared. */
static bool wild, altering;
/* The same for pictures: the table at C:A1B8 has $AB of them. An altered state can ask for one beyond it, whose list of sprites then lies where
 * the console has no memory at all ($40AD, seed 7) and reads give what was last on the wires. Left out only then, and only in altered states. */
static u8 *passed, seen[PRG_SIZE]; static long wall_n[96], wall_bad[96]; static int cur_test, variants, hybrid;
static long handovers;
static int differ(const Nes *want, u8 *got, int *first) {
  int n = 0;
  for (int i = 0; i < 0x800; i++) { if (ignored(i)) continue; if (want->ram[i] != got[i] && n++ == 0) *first = i; }
  return n;
}
static const char *hw_first;   /* what the two versions left in the hardware */
static int hw_differ(const Nes *w, const Nes *g, u8 ppuctrl) {
#define HW(name, cond) if (cond) { hw_first = name; return 1; }
  HW("name tables", memcmp(w->nt, g->nt, sizeof w->nt)) HW("tile memory", memcmp(w->chr_ram, g->chr_ram, sizeof w->chr_ram)) HW("colours", memcmp(w->palette, g->palette, 32)) HW("sprites", memcmp(w->oam, g->oam, 256))
  HW("tile banks", memcmp(w->reg, g->reg, 6)) HW("mirroring", w->mirroring != g->mirroring) HW("line counter", w->irq_latch != g->irq_latch || w->irq_enabled != g->irq_enabled || w->irq_reload != g->irq_reload)
  /* the original also writes its copy of $2000 back whenever it changes program banks; the C has no banks to change */
  HW("$2000", w->ctrl != g->ctrl && (ctrl_set || w->ctrl != ppuctrl)) HW("$2001", w->mask != g->mask) HW("scroll", w->fine_x != g->fine_x || ((w->t ^ g->t) & ((w->t >> 10 & 3) == (ppuctrl & 3) ? 0xF3FF : 0xFFFF)))
  return 0;
}
static Write log_rom[4096]; static int log_n;
/* runs both versions from N. Leaves the state after the ROM's version in *want and the C's memory in ram[]. 0 = same, >0 differ, -1 = no answer from the ROM */
static int both(Test *t, Nes *want, int *first, int *cycles, int *same_as_before) {
  Nes s0 = N;
  while (trace_n) seen[trace_list[--trace_n]] = 0;
  trace_exec = seen; memset(wrote, 0, sizeof wrote); trace_write = wrote;
  if (t->gen & TO_A299) finish_at[0] = 0xA299;
  if (t->gen & TO_FRAME_END) { finish_at[0] = FRAME_END; finish_at[1] = SPEECH; }
  apu_n = 0;
  irq_due = 0; wild = false;
  if (t->fn == t_int) by_rti = s0.ram[4] & 0x80 || s0.ram[4] == 2 || s0.ram[4] == 0x46 ? 1 : 2;
  int r = nes_finish(1500000); by_rti = 0;
  log_n = apu_n > 4096 ? 4096 : apu_n; memcpy(log_rom, apu_log, sizeof *apu_log * (size_t)log_n); apu_n = 0;
  trace_exec = 0; memset(finish_at, 0, sizeof finish_at); trace_write = 0;
  if (r) { N = s0; return -1; }
  if (wild) { N = s0; return -2; }                             /* only in altered states: it jumps to an address that is no address */
  /* the picture of the turning ball is taken from ($67). If the number of the picture is beyond its table, that points into
   * the stack, and the ROM draws its own return addresses. Counted as skipped, and reported if it happens in a real call. */
  if (t->gen & TO_FRAME_END && s0.ram[4] <= 4 && !(t->gen & (G_SCREEN | G_STAGE)) && wrote[0x68] && N.ram[0x68] < 0x80) { N = s0; return -3; }
  /* the lists of what lies above the ball (C:B4F3, C:B511) are for 30 columns. A ball at the very edge of the picture takes a list address
   * out of what follows them. Only altered states get there; reported if a real call does. */
  if (t->gen & TO_FRAME_END && s0.ram[4] <= 4 && !(t->gen & (G_SCREEN | G_STAGE)) && wrote[0x68]) { u8 left = (u8)(N.ram[0x3DB + N.ram[0x51] % 3] - 8) >> 3; if (left >= 28) { N = s0; return -4; } }
  *want = N; *cycles = (int)(N.cycles - s0.cycles);
  N = s0; memcpy(ram, N.ram, sizeof ram);
  cur_test = (int)(t - tests); alarm(5);
  handed_over = 0; ctrl_set = armed = false; spent = 0;
  t->fn();
  alarm(0);
  u8 a = N.a;
  int n = differ(want, ram, first);
  if ((t->gen & REG_A) && a != want->a) { n++; *first = 0xA; }
  hw_first = 0;
  if (hw_differ(want, &N, want->ram[2])) { n++; *first = 0xB; }
  bool same_log = apu_n == log_n; for (int i = 0; same_log && i < log_n; i++) same_log = apu_log[i].addr == log_rom[i].addr && apu_log[i].val == log_rom[i].val;
  if (!same_log && getenv("STATE")) { for (int i = 0; i < 12; i++) { if (i < log_n) printf(" rom %X=%02X", log_rom[i].addr, log_rom[i].val); if (i < apu_n) printf(" c %X=%02X", apu_log[i].addr, apu_log[i].val); } printf(" end %X\n", want->pc); }
  if (hw_first && getenv("STATE")) printf(" line counter: latch %02X/%02X on %d/%d reload %d/%d\n", want->irq_latch, N.irq_latch, want->irq_enabled, N.irq_enabled, want->irq_reload, N.irq_reload);
  if (!same_log) { hw_first = "sound registers"; n++; *first = 0xD; }
  if (t->gen & TO_FRAME_END && want->pc != (handed_over ? handed_over : FRAME_END)) { n++; *first = 0xC; }
  handovers += handed_over != 0;
  int f2; *same_as_before = differ(&s0, ram, &f2) == 0;
  N = s0;
  return n;
}
extern u8 wwatch[]; extern void (*wwatch_fn)(u16, u8, u32);
static void told(u16 a, u8 v, u32 pc) { printf("   ROM writes %03X=%02X at %X:%04X\n", a, v, pc >> 13, pc & 0x1FFF); }
static long reached[256], acts[2][8];                 /* how often a screen was compared; the stages by act: 0-5, 6 play, 7 title */
static int judge(Test *t, const char *kind, Nes *want, int *cycles) {
  int first = -1, same = 0; u8 a = N.a, x = N.x, y = N.y; Nes s0 = N; altering = kind[0] == 'a';
  if (t->gen & (G_STAGE | G_SCREEN)) { u8 *r = N.ram; reached[r[4]]++; if (r[4] == 0x48) acts[r[0x6AD] >> 7][r[0x6A5] != 8 ? 7 : r[0x7B2] & 0x80 ? 6 : r[0x7B2]]++; }
  int n = both(t, want, &first, cycles, &same);
  /* Left out, altered states only: stage 1's car that gives the ball back (kind $20) while the stage won is 4. The ROM then (2:B7B1)
   * draws with $3A as it is, and nothing has set it: it holds what the last routine that counts with it left there (seen: the pad
   * reading, a bit walk in bank 1). The C does not keep such leftovers. Probably no game gets there: the car belongs to stage 1. */
  if (n >= 0 && altering && s0.ram[0xE6] == 4 && s0.ram[0xD0]) for (int i = 0; i < 4; i++) if (s0.ram[0x67B + i] == 0x20) { n = -5; N = s0; }
  if (n < 0) { if (t->skip++ < 3 || kind[0] != 'a') printf("  skipped %s (%s): %s; A=%02X X=%02X Y=%02X tile %02X\n", t->name, kind, n == -1 ? "the ROM did not come back" : n == -2 ? "a sound or picture list leads nowhere" : n == -4 ? "the ball is beside the picture" : n == -5 ? "a thing of stage 1 in stage 4 reads a leftover" : "the ROM draws its own stack", a, x, y, s0.ram[0x42C + (x < 3 ? x : 0)]); return n; }
  if (t->gen & G_TYPE) wall_n[a]++;
  if (!n) { t->pass++; t->changed += !same; for (int i = 0; i < trace_n; i++) passed[trace_list[i]] = 1; return 0; }
  t->fail++; if (t->gen & G_TYPE) wall_bad[a]++;
  if (t->fail <= 4) {
    printf("  FAIL %s (%s) A=%02X X=%02X Y=%02X:", t->name, kind, a, x, y); int k = 0;
    for (int i = 0; i < 0x800 && k < 60; i++) if (!ignored(i) && want->ram[i] != ram[i]) { printf(" %03X:%02X>%02X/%02X", i, s0.ram[i], want->ram[i], ram[i]); k++; }
    if (hw_first) printf(" hardware: %s", hw_first);
    printf(" [state %02X>%02X/%02X frame %d end %04X handed %04X]\n", s0.ram[4], want->ram[4], ram[4], (int)s0.frame, want->pc, handed_over);
    if (getenv("STATE") && (first > 15 || first < 10)) {                       /* who writes the first byte that differs? */
      Nes keep = N; N = s0; wwatch_fn = told; wwatch[first] = 1; if (t->gen & TO_FRAME_END) { finish_at[0] = FRAME_END; finish_at[1] = SPEECH; }
      nes_finish(1500000); wwatch[first] = 0; memset(finish_at, 0, sizeof finish_at); N = keep;
      if (t->fn == t_nmi && getenv("LEFT")) {                  /* does play read a scratch byte that SendTransfer left over? */
        Nes k = N; u8 cram[0x800]; memcpy(cram, ram, 0x800);
        N = s0; for (int i = 0; i < NT; i++) if (tests[i].fn == t_frame) finish_at[0] = tests[i].addr;
        nes_finish(1500000); finish_at[0] = 0; Nes mid = N;
        N = s0; memcpy(ram, s0.ram, 0x800); SendTransfer(); for (int i = 0; i < 0x800; i++) if (ram[i] != mid.ram[i]) printf(" [%03X %02X/%02X]", i, mid.ram[i], ram[i]); printf(" sp %02X pc %04X\n", mid.sp, mid.pc);
        for (int i = -1; i < NS; i++) { N = s0; memcpy(ram, s0.ram, 0x800); alarm(5); SendTransfer(); if (i >= 0) ram[scratch[i]] = mid.ram[scratch[i]]; else for (int j = 0; j < NS; j++) ram[scratch[j]] = mid.ram[scratch[j]]; PlayFrame(); alarm(0); int f, d = differ(want, ram, &f); printf(" %s%02X:%d", i < 0 ? "all" : "", i < 0 ? 0 : scratch[i], d); }
        printf("\n"); N = k; memcpy(ram, cram, 0x800); }
      printf("   FrameCount after: ROM %02X, C %02X; stage %02X %02X\n", want->ram[7], ram[7], s0.ram[0xD0], s0.ram[0xE9]); printf("   ends at %04X, C handed over %04X; before: line interrupt %d, GameState %02X, FrameCount %02X, Part %02X\n", want->pc, handed_over, s0.irq_line, s0.ram[4], s0.ram[7], s0.ram[0xBC]); }
    if (getenv("STATE")) { static const u16 at[] = { 0x3C0,0x3C3,0x3CF,0x3D2,0x3D5,0x3B7,0x3C6,0x3BA,0x3BD,0x3C9,0x3CC,0x408,0x3ED,0x3F0,0x3F3,0x3F6,0x405,0x447,0x799,0x42F,0x432,0x3FC,0x402,0x3FF,0x9E,0xA1,0xA4 };
      for (u32 i = 0; i < sizeof at / 2; i++) printf(" %03X=%02X.%02X.%02X", at[i], s0.ram[at[i]], s0.ram[at[i] + 1], s0.ram[at[i] + 2]);
      printf(" kinds"); for (int i = 0; i < 4; i++) printf(" %02X(%02X %02X %02X %02X %02X b%02X)", s0.ram[0x67B + i], s0.ram[0x673 + i], s0.ram[0x677 + i], s0.ram[0x67F + i], s0.ram[0x683 + i], s0.ram[0x687 + i], s0.ram[0x6B1 + i]); printf("\n");
      printf(" list"); for (int i = 0; i < 8; i++) printf(" %02X", s0.ram[0x648 + i]); printf(" after"); for (int i = 0; i < 8; i++) printf(" %02X", want->ram[0x648 + i]); printf("\n");
      printf(" 0F=%02X AC=%02X D0=%02X 77=%02X 78=%02X BTS=%02X\n", s0.ram[0x0F], s0.ram[0xAC], s0.ram[0xD0], s0.ram[0x77], s0.ram[0x78], s0.ram[0x8B]); }
  }
  return n;
}
static const char *one;        /* T=<name>: look at this routine only */
static int depth, control, only = -1;   /* only: scramble just this one, to find who reads it */
static int on_hook(u32 o) {
  if (o == (12 << 13 | 0x0137) || o == (12 << 13 | 0x0184)) { wild |= altering && N.ram[0x36] > 0xAA && N.ram[0x3F] < 0x80; return 0; }
  if (o == (6 << 13 | 0x0DB7)) { wild |= altering && N.a > 0x18; return 0; }
  if (o == (6 << 13 | 0x0D51) || o == (6 << 13 | 0x0B56)) { u16 p = N.ram[0x27] | N.ram[0x28] << 8; wild |= altering && p < 0x8000 && (p < 0x60 || p > 0x70); return 0; }
  if (depth) return 0;
  Test *t = 0; for (int i = 0; i < NT; i++) if (off(&tests[i]) == o && (!tests[i].when || tests[i].when())) t = &tests[i];
  if (!t || (one && strcmp(one, t->name))) return 0;
  depth = 1; Nes s0 = N, want; int cycles, r;
  t->calls++;
  if (hybrid) {
    /* An interrupt that would come during the routine comes at its end. That is so in the control run too, which takes the
     * same routines from the ROM: all that differs between the two runs is whose code did the work. */
    if (control) { int first, same; r = both(t, &want, &first, &cycles, &same); } else r = judge(t, "hybrid", &want, &cycles);
    if (r < 0) { N = s0; depth = 0; return 0; }
    N = want;
    if (!control) {
      for (int i = 0; i < 0x800; i++) if (i < STACK || i >= 0x200) N.ram[i] = ram[i];
      /* $34 to $37 are not scrambled but stay as the C left them: the game-over screen (0:AF39) makes two of its colours from
       * them, and the best ten the colours of rows that are not there, both without setting them first. */
      for (int i = 3; i < NS; i++) if (!(scratch[i] >= 0x34 && scratch[i] <= 0x37) && wrote[scratch[i]] && (only < 0 || only == i)) N.ram[scratch[i]] = (u8)rnd();
      N.ram[1] = want.ram[1]; N.ram[0x10] = want.ram[0x10]; N.ram[0x11] = want.ram[0x11];
      if (!(t->gen & REG_A) && (only < 0 || only == NS)) N.a = (u8)rnd();
    }
    N.cycles = s0.cycles; N.line = s0.line; N.dot = s0.dot; N.frame = s0.frame; N.status = s0.status; N.v = s0.v; N.t = s0.t; N.nmi_pending = s0.nmi_pending; N.irq_line = s0.irq_line; N.irq_counter = s0.irq_counter; N.irq_enabled = s0.irq_enabled; N.irq_reload = s0.irq_reload;
    nes_time(cycles); depth = 0; return 1;
  }
  static int fresh; static u8 last_st, last_act;               /* screens and stages: every frame after a change */
  if (t->gen & (G_STAGE | G_SCREEN)) { if (N.ram[4] != last_st || N.ram[0x7B2] != last_act) fresh = 40; last_st = N.ram[4]; last_act = N.ram[0x7B2]; if (fresh) fresh--; }
  if (t->calls < 200 || (t->gen & (G_STAGE | G_SCREEN) && fresh) || R(8) == 0) {
    judge(t, "real call", &want, &cycles);
    if (!(t->gen & NO_VARY) && (t->calls % 3 == 0 || t->calls < 40)) for (int v = 0; v < (t->calls < 40 ? variants * 12 : variants); v++) { N = s0; vary(t); judge(t, "altered", &want, &cycles); }
  }
  N = s0; depth = 0; return 0;
}
#include <execinfo.h>
static void hung(int s) { (void)s; void *bt[20]; backtrace_symbols_fd(bt, backtrace(bt, 20), 1); printf("  the C did not come back from %s, state %02X act %02X kind %02X\n", tests[cur_test].name, N.ram[4], N.ram[0x7B2], N.ram[0x6AD]); fflush(stdout); _exit(3); }
#include "play.h"
int main(int n, char **v) {
  if (n < 4 || nes_load("build/base.nes")) return 2;
  prg = nes_prg();
  one = getenv("T");
  if (getenv("ONLY")) only = atoi(getenv("ONLY"));
  flat_irq = 1; seed = atoi(v[2]); hybrid = v[1][0] == 'h'; ps = rs = (u32)atoi(v[2]) * 2654435761u + 1; int frames = atoi(v[3]); variants = n > 4 ? atoi(v[4]) : 0;
  for (int i = 0; i < NS; i++) is_scratch[scratch[i]] = 1;
  passed = calloc(PRG_SIZE, 1); signal(SIGALRM, hung); hook_fn = on_hook;
  for (int i = 0; i < NT; i++) hook[off(&tests[i])] = 1;
  hook[12 << 13 | 0x0137] = hook[12 << 13 | 0x0184] = hook[6 << 13 | 0x0DB7] = hook[6 << 13 | 0x0D51] = hook[6 << 13 | 0x0B56] = 1;
  int bad_frames = 0, first_bad = -1; 
  if (hybrid) {                                                /* twin run on the ROM alone, frame by frame */
    Nes a, b; nes_power(); a = b = N; u32 pa = ps; int f;
    for (f = 0; f < frames; f++) {
      N = a; control = 1; u8 was[0x800]; memcpy(was, a.ram, sizeof was); play(f); u8 pad = N.pad[0]; for (int i = 0; i < 0x800; i++) if (N.ram[i] != was[i]) b.ram[i] = N.ram[i]; if (nes_frame()) { printf("ROM run stopped\n"); return 1; } a = N;
      N = b; control = 0;
      N.pad[0] = pad; if (nes_frame()) { printf("hybrid run stopped at frame %d\n", f); return 1; } b = N;
      static bool ten; ten = a.ram[4] == 0x3E || (ten && a.ram[4] & 0x80);
      if (ten) for (int k = 0; k < 4; k++) if (!(a.ram[0x128 + k] & 0x80)) { static const u8 col[] = { 6, 7, 14, 15 }; b.ram[0x38F + col[k]] = a.ram[0x38F + col[k]]; b.palette[col[k]] = a.palette[col[k]]; }   /* rows that are not there, see twin.c */
      int d = 0, at = 0; for (int i = 0; i < 0x800; i++) if (!((i >= STACK && i < 0x200) || is_scratch[i]) && a.ram[i] != b.ram[i] && d++ == 0) at = i;
      if (memcmp(a.nt, b.nt, sizeof a.nt) || memcmp(a.oam, b.oam, 256) || memcmp(a.palette, b.palette, 32)) { if (!d++) at = 0xFFF; }
      if (d) { bad_frames++; if (first_bad < 0) { first_bad = f; printf("  first difference at frame %d: %d bytes, %03X: %02X/%02X\n", f, d, at, a.ram[at & 0x7FF], b.ram[at & 0x7FF]); } if (bad_frames > 200) break; }
    }
    (void)pa; long c = 0, fl = 0; for (int i = 0; i < NT; i++) { c += tests[i].calls; fl += tests[i].fail; }
    printf("hybrid seed %s: %d frames, %ld calls answered by the C, %ld wrong, %d frames differ\n", v[2], f, c, fl, bad_frames);
    return bad_frames || fl;
  }
  nes_power();
  for (int f = 0; f < frames; f++) { play(f); if (nes_frame()) { printf("stopped at frame %d\n", f); return 1; } }
  int bad = 0;
  printf("handed over %ld\n", handovers);
  for (int i = 0; i < NT; i++) { Test *t = &tests[i]; printf("%-16s %s calls %ld compared %ld (changed something %ld) failed %ld skipped %ld\n", t->name, t->fail ? "FAIL" : t->pass ? "PASS" : "NODATA", t->calls, t->pass + t->fail, t->changed, t->fail, t->skip); bad |= t->fail > 0; }
  printf("frames by state:"); for (int i = 0; i < 256; i++) if (reached[i]) printf(" %02X:%ld", i, reached[i]);
  for (int j = 0; j < 2; j++) { printf(" %s:", j ? "race" : "gallery"); for (int i = 0; i < 8; i++) printf(" %ld", acts[j][i]); } printf("\n");
  int k = 0; for (int i = 0; i < 96; i++) if (wall_bad[i]) printf("%s%02X(%ld/%ld)", k++ ? " " : "  wall types that fail: ", i, wall_bad[i], wall_n[i]); if (k) printf("\n");
  if (n > 5) { FILE *f = fopen(v[5], "wb"); fwrite(passed, 1, PRG_SIZE, f); fclose(f); }
  return bad;
}
