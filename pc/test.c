/* Does the PC program behave like the original? Two questions.
 *   frame  every frame of a game in the interpreter is done again by the console of pc/, from the same memory and the same place in
 *          the picture: memory, picture unit and every pixel are compared. Skipped, and counted: frames that begin or end in
 *          the middle of longer work (loading, speech), since the C cannot be put into the middle of it.
 *   run    both play from the power switch with the same buttons on the same frame, nothing is ever set equal. Says how far they
 *          stay the same, and how long loading and speech took on both sides.
 * usage: pctest frame|run <seed> <frames> */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../tools/emu/nes.h"
#include "../c/game.h"
#include "console.h"
extern Nes N; extern u8 chr_rom[], nes_screen[]; extern int render, apu_n;
int nes_load(const char *), nes_step(void); void nes_power(void); u8 nes_peek(u16); const u8 *nes_prg(void); int nes_frame(void);
#include "../c/tests/play.h"
enum { IDLE = 0xFA70 };
static int see = -1, now;                                      /* SEE=<frame>: every write to the picture unit and the mapper, with line and dot */
void __real_hw_write(u16 a, u8 v);
void __wrap_hw_write(u16 a, u8 v) { __real_hw_write(a, v); if (now == see && (a < 0x2008 || a >= 0x8000)) printf("C   %3d.%3d %04X=%02X\n", con.line, con.dot, a, v); }
static int rom_wrote(u32 off) { (void)off; if (now != see) return 0; u8 op = nes_peek(N.pc); u16 a = nes_peek(N.pc + 1) | nes_peek(N.pc + 2) << 8;
  if (op >= 0x8C && op <= 0x8E && ((a >= 0x2000 && a < 0x2008) || a >= 0x8000)) printf("ROM %3d.%3d %04X=%02X\n", N.line, N.dot + 12, a, op == 0x8C ? N.y : op == 0x8D ? N.a : N.x);
  if (op == 0xEE && a >= 0x8000) printf("ROM %3d.%3d %04X inc\n", N.line, N.dot + 18, a);
  return 0; }
static void same_place(void) {
#define TAKE(m) memcpy(&con.m, &N.m, sizeof con.m);
  memcpy(ram, N.ram, sizeof ram); memcpy(con.reg, N.reg, 8); TAKE(nt) TAKE(chr_ram) TAKE(palette) TAKE(oam) TAKE(pad)
  con.select = N.bank_select; con.mirroring = N.mirroring; con.latch = N.irq_latch; con.counter = N.irq_counter; con.reload = N.irq_reload;
  con.irq_on = N.irq_enabled; con.irq_line = N.irq_line; con.ctrl = N.ctrl; con.mask = N.mask; con.status = N.status; con.oam_addr = N.oam_addr;
  con.toggle = N.toggle; con.fine_x = N.fine_x; con.read_buffer = N.read_buffer; con.v = N.v; con.t = N.t; con.line = N.line; con.dot = N.dot; con.frame = N.frame;
  con.nmi_pending = N.nmi_pending; con.irq_masked = N.p >> 2 & 1;
}
static const u16 scratch[] = { 0x01, 0x10, 0x11, 0x2C, 0x2D, 0x2E, 0x2F, 0x30, 0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x37, 0x3A, 0x3B, 0x26, 0x27, 0x28, 0x29, 0x2A, 0x2B, 0x3E, 0x3F, 0x40, 0x41, 0x45, 0x46, 0x186, 0x187, 0x52 };  /* as in c/tests/twin.c */
static u8 leave[0x800];
static int memory(char *list) { int n = 0; *list = 0; for (int i = 0; i < 0x800; i++) if (!leave[i] && N.ram[i] != ram[i] && n++ < 6) sprintf(list + strlen(list), " %03X:%02X/%02X", i, N.ram[i], ram[i]); return n; }
static void what(int x, int y) {
  int h = N.ctrl & 0x20 ? 16 : 8;
  for (int s = 0; s < 64; s++) for (int k = 0; k < 2; k++) { u8 *o = k ? con.oam : N.oam; o += s * 4; int d = y - 1 - o[0]; if (d >= 0 && d < h && x >= o[3] && x < o[3] + 8) printf("  %s sprite %d: %02X %02X %02X %02X\n", k ? "C" : "ROM", s, o[0], o[1], o[2], o[3]); }
  for (int k = 0; k < 32; k++) printf("%02X/%02X ", N.palette[k], con.palette[k]);
  printf("mask %02X ctrl %02X banks %02X %02X\n", N.mask, N.ctrl, N.reg[0], N.reg[1]);
}
static bool idle(void) { return N.pc == IDLE; }
int main(int c, char **v) {
  if (c < 4 || nes_load("build/base.nes")) return 2;
  bool run = v[1][0] == 'r'; seed = atoi(v[2]); int frames = atoi(v[3]); ps = (u32)seed * 2654435761u + 1; render = 1;
  for (unsigned i = 0; i < sizeof scratch / sizeof *scratch; i++) leave[scratch[i]] = 1;
  for (int i = 0x180; i < 0x200; i++) leave[i] = 1;            /* the original's stack, the masks of the ball under it are lent */
  for (int i = 0x100; i < 0x110; i++) leave[i] = 1;            /* its start at the power switch */
  extern u8 hook[]; extern int (*hook_fn)(u32); if (getenv("SEE")) { see = atoi(getenv("SEE")); memset(hook, 1, 0x20000); hook_fn = rom_wrote; }
  nes_power(); con_power(nes_prg(), chr_rom); static int16_t noise[SOUND_MAX]; char list[200];
  long same = 0, skipped = 0, stack = 0, known = 0, bad_mem = 0, bad_pic = 0, bad_ppu = 0, pixels = 0; int by[256] = { 0 }, first = -1, first_pic = -1, bad_lines = 0; long work[2] = { 0 };
  while (con.busy || !con.frame) { con_frame(); con_sound(noise, SOUND_MAX); if (con.frame > 2000) { printf("the start never ends\n"); return 1; } if (run) break; }
  if (run) nes_frame();
  for (int f = 1; f < frames; f++) {
    now = f; u8 was[0x800]; memcpy(was, N.ram, sizeof was); play(f); for (int i = 0; i < 0x800; i++) if (N.ram[i] != was[i]) ram[i] = N.ram[i];
    con.pad[0] = N.pad[0]; bool from = idle() && !con.busy; u8 st = N.ram[4];
    if (!run && from) same_place();
    if (nes_frame()) { printf("frame %d: the ROM stopped, state %02X\n", f, N.ram[4]); break; }
    apu_n = 0;
    if (run) {
      con_frame(); con_sound(noise, SOUND_MAX); work[0] += !idle(); work[1] += con.busy;
      if (!idle() || con.busy) { if (idle() != !con.busy && first < 0 && getenv("SEE")) printf("frame %d: only %s is at work, state %02X/%02X\n", f, con.busy ? "the C" : "the ROM", N.ram[4], ram[4]); continue; }
      int m = memory(list); if (m && first < 0) { first = f; printf("frame %d: first difference, state %02X/%02X, %d bytes%s\n", f, N.ram[4], ram[4], m, list); }
      int p = memcmp(con_screen, nes_screen, sizeof con_screen); if (p && first_pic < 0) first_pic = f;
      if (first < 0) same++;
      continue;
    }
    static u8 last[sizeof con_screen]; 
    static long took[2][65536]; static int key, times[65536]; took[0][key] += !idle();       /* how long did the same work take on both sides? */
    if (!from) { skipped++; if (idle() && key) { times[key]++; key = 0; } if (f == frames - 1) goto end; continue; }
    long was_late = con_late; con_frame(); con_sound(noise, SOUND_MAX); if (con_late != was_late && getenv("PIX")) printf("frame %d: late, state %02X, ROM's $%04X\n", f, st, N.pc);
    if (con.busy) for (int k = 0; con.busy; k++) { if (!k) { key = st << 8 | ram[4]; if (getenv("PIX")) printf("frame %d: long work, state %02X, ROM %04X\n", f, st, N.pc); } took[1][key] += k > 0; con_frame(); con_sound(noise, SOUND_MAX); if (k > 1000) { printf("frame %d: the C does not end its work, state %02X/%02X, frame count %02X, control %02X, mask %02X, handler %02X%02X, line interrupt on %d waiting %d masked %d latch %02X counter %02X\n", f, N.ram[4], ram[4], FrameCount, con.ctrl, con.mask, ram[0x19], ram[0x18], con.irq_on, con.irq_line, con.irq_masked, con.latch, con.counter); return 1; } }           /* longer work has begun: the C ends it, and is set equal later */
    if (!idle() || N.ram[4] & 0x80 || st == 0x46) { skipped++; continue; }
    int m = memory(list), p = 0, l0 = -1, l1 = 0; for (int i = 0; i < 256 * 240; i++) if (con_screen[i] != nes_screen[i]) { p++; if (p == 1 && getenv("PIX")) printf("first other pixel %d,%d: ROM %02X C %02X, before %02X\n", i & 255, i >> 8, nes_screen[i], con_screen[i], last[i]), what(i & 255, i >> 8); l1 = i >> 8; if (l0 < 0) l0 = l1; }
    int u = memcmp(con.nt, N.nt, sizeof con.nt) || memcmp(con.chr_ram, N.chr_ram, sizeof con.chr_ram) || memcmp(con.palette, N.palette, 32) || memcmp(con.oam, N.oam, 256);
    if (m && N.ram[4] <= 4 && N.ram[0x68] < 0x80) { stack++; continue; }                   /* as in referee.c: a forced ball whose picture the original takes out of its own stack */
    /* known, and counted: 1. on the picture with the road sign the banks change in line 115, a few dots earlier or later than in the
     * original; 2. the first picture after a bonus stage begins while the original is still at work, which takes no time here */
    if (!m && !u && p && ((st >= 6 && st <= 10 && l0 == 115 && l1 == 115 && p <= 40) || (st == 0x4C && !N.ram[4]))) { known++; memcpy(last, con_screen, sizeof last); continue; }
    if (m || p || u) { bad_mem += !!m; bad_pic += !!p; bad_ppu += !!u; pixels += p; by[st]++; if (bad_lines < 24 && (m || by[st] < 4)) { bad_lines++; printf("frame %d state %02X -> %02X/%02X: memory %d%s; picture unit %s; %d pixels, lines %d to %d\n", f, st, N.ram[4], ram[4], m, list, u ? "differs" : "same", p, l0, l1); } }
    else same++;
    memcpy(last, con_screen, sizeof last);
    end: if (f == frames - 1 && getenv("WORK")) for (int i = 0; i < 65536; i++) if (times[i]) printf("work from state %02X (%02X): %d times, frames ROM %ld C %ld\n", i >> 8, i & 255, times[i], took[0][i], took[1][i]);
  }
  if (run) printf("run seed %d: %d frames, the first %ld compared ones the same, first other memory at %d, first other picture at %d; frames of longer work: ROM %ld, C %ld; %ld late\n", seed, frames, same, first, first_pic, work[0], work[1], con_late);
  else { printf("frame seed %d: %ld the same, %ld with other memory, %ld with another picture (%ld pixels), %ld with another picture unit, %ld with a known difference in the picture, %ld skipped, %ld with the ball's picture out of the stack; %ld late; by state:", seed, same, bad_mem, bad_pic, pixels, bad_ppu, known, skipped, stack, con_late); for (int i = 0; i < 256; i++) if (by[i]) printf(" %02X:%d", i, by[i]); printf("\n"); }
  return !run && (bad_mem || bad_pic || bad_ppu);
}
