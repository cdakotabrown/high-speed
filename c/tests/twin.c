/* The twin: the game is played twice from the power switch with the same buttons, once by the ROM in the interpreter and once
 * by the C alone. The C keeps its own memory and its own picture unit, nothing is copied to it from the ROM's side (one
 * exception, "overruns", see below). At the end of each frame's logic both are compared: memory, the picture unit's memory,
 * tile banks, and everything that was written to the sound unit since the last time, in order.
 *
 * The C knows no time. Work that takes longer than a frame (loading a screen, speech) is interrupted in the ROM by the next
 * frame's interrupt. Where that happened is counted in accesses to the hardware ($2007 and writes to $4000-$4017) and starts of music since the work began,
 * and the C is interrupted at the same count.
 *
 * Overruns: on four screens the original does not finish a frame in time now and then. The next interrupt then throws the rest
 * of that frame away. The C cannot know where that
 * was; its frame is dropped too, and its memory is set to the ROM's. Each one is counted.
 *
 * usage: twin <seed> <frames> [map]      exit code 0: no difference; 4: none, but the original itself crashed on the way (only in the seeds from
 * 100 on, in which things are forced that a game may never have together). map: which instructions of the ROM ran */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ucontext.h>
#include "../../tools/emu/nes.h"
#include "game.h"
extern Nes N; extern u32 nes_touch; extern u8 nes_pad_taken; extern Write apu_log[]; extern int apu_n;
int nes_load(const char *), nes_step(void); void nes_power(void); u8 nes_rd(u16), nes_peek(u16); void nes_wr(u16, u8); const u8 *nes_prg(void);
#include "play.h"
void Reset(void); void Nmi(void); void Irq(void);
u8 ram[0x800]; const u8 *prg;
enum { STACK = 0x1C0, IDLE = 0xFA70, IDLE_IRQ = 0xFFAD, FOREVER = 0x7FFFFFFF };

/* ---- the C's side ---- */
static Nes other;                                              /* the side that is not at work */
static ucontext_t home, work; static char stack[1 << 20]; static bool working, inside;
static u32 done, until; static long spins;                     /* accesses since the work began */
static u32 sound[2], sounds[2]; static u32 last_writes[2][256];
static void heard(int who, u16 a, u8 v) { last_writes[who][sounds[who] & 255] = (u32)(a << 8 | v); sound[who] = (sound[who] ^ (u32)(a << 8 | v)) * 16777619u; sounds[who]++; }
static void swap(void) { Nes t = N; N = other; other = t; }
static bool at_once;
static void breath(void) { while (inside && !at_once && done >= until) { inside = false; swapcontext(&work, &home); inside = true; } }
static bool counted(u16 r) { return r == 0x2007 || (r >= 0x4000 && r < 0x4018); }
void hw_write(u16 r, u8 v) {
  if (counted(r)) { breath(); if (inside) done++; }
  if (r == 0x4016 && v & 1) { u8 taken = nes_pad_taken; N.pad[0] = taken; nes_wr(r, v); nes_pad_taken = taken; return; }
  if (r == 0x4014) memcpy(N.ram + 0x200, ram + 0x200, 256);
  if (r >= 0x4000 && r < 0x4018 && r != 0x4014 && r != 0x4016) heard(1, r, v);
  nes_wr(r, v); apu_n = 0;
}
u8 hw_read(u16 r) { if (r == 0x2007) { breath(); if (inside) done++; } return nes_rd(r); }
                                                               /* the ROM's line interrupt was waiting already and came with the CLI */
void hw_waiting(void) { if (inside && done >= until) breath(); }
void hw_idle(void) {}                                          /* the ROM's second interrupt is passed on like any other */
void hw_irq_on(void) { if (inside && at_once) { at_once = false; inside = false; swapcontext(&work, &home); inside = true; } }
static bool rom_waits;                                         /* the ROM was in such a loop when the interrupt came */
/* the start of a piece of music counts like an access: it changes what the sound part of the interrupt works on */
static int on_music(u32 o) { (void)o; nes_touch++; return 0; }
void __real_PlayMusic(u8 n); void __real_ChangeMusic(void);
void __wrap_PlayMusic(u8 n) { breath(); if (inside) done++; __real_PlayMusic(n); }
void __wrap_ChangeMusic(void) { if (!(MusicWanted & 0x80)) { breath(); if (inside) done++; } __real_ChangeMusic(); }
static int frame_no;
void hw_spend(int c) {
  if (inside && done >= until) {
    while (!at_once && done >= until && !rom_waits && (ram[4] == 2 || ram[4] == 0x46)) { inside = false; swapcontext(&work, &home); inside = true; }
    return;
  }
  if (++spins > 50000000) { printf("frame %d: the C waits for something that does not come, state %02X; the ROM is at %04X, state %02X, accesses %u of %u\n", frame_no, ram[4], other.pc, other.ram[4], done, until); exit(3); }
}
static void (*job)(void);
static void body(void) { inside = true; job(); inside = false; working = false; swapcontext(&work, &home); }
static void begin(void (*fn)(void)) { getcontext(&work); work.uc_stack.ss_sp = stack; work.uc_stack.ss_size = sizeof stack; work.uc_link = &home; job = fn; done = 0; working = true; makecontext(&work, body, 0); }
static void go_on(u32 to) { if (!working) return; until = to; spins = 0; inside = true; swapcontext(&home, &work); inside = false; }

/* ---- comparing ---- */
static const u16 scratch[] = { 0x01, 0x10, 0x11, 0x2C, 0x2D, 0x2E, 0x2F, 0x30, 0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x37, 0x3A, 0x3B, 0x26, 0x27, 0x28, 0x29, 0x2A, 0x2B, 0x3E, 0x3F, 0x40, 0x41, 0x45, 0x46, 0x186, 0x187, 0x52 };   /* as in referee.c, with the reasons there */
static u8 is_scratch[0x800]; static int masks; static u32 made;                             /* accesses of the ROM's last piece of work */
static long lent, unused, compared, bad, overruns, nested, lines;
static bool new_game;                                          /* until the first game $100 holds a return address: the original starts its stack at $00 */
static void compare(const char *when) {                        /* N is the ROM's side, `other` the C's */
  const char *what = 0; int n = 0, first = 0; char list[200] = "";
  if (N.ram[4] == 0x1C) new_game = true;
  if (masks) { memcpy(ram + 0x100 + masks - 15, N.ram + 0x100 + masks - 15, 16); masks = 0; lent++; }
  if (N.ram[4] == 0x3E) for (int k = 0; k < 4; k++) if (!(N.ram[0x128 + k] & 0x80)) {         /* best ten: colours that no row uses are what was left at $34-$37 */
    static const u8 at[] = { 6, 7, 14, 15 }; ram[0x38F + at[k]] = N.ram[0x38F + at[k]]; other.palette[at[k]] = N.palette[at[k]]; unused++; }
  for (int i = 0; i < 0x800; i++) if (!(i >= STACK && i < 0x200) && !is_scratch[i] && N.ram[i] != ram[i] && (i != 0x100 || new_game)) { if (!n++) first = i; if (n < 9) sprintf(list + strlen(list), " %03X:%02X/%02X", i, N.ram[i], ram[i]); }
  (void)first;
#define HW(name, m) if (memcmp(&N.m, &other.m, sizeof N.m)) what = name;
  HW("name tables", nt) HW("tile memory", chr_ram) HW("colours", palette) HW("sprites", oam) HW("mirroring", mirroring) HW("$2001", mask)
  if (memcmp(N.reg, other.reg, 6)) what = "tile banks";
  if (sound[0] != sound[1]) what = "sound registers";
  if (!what && done != made) { what = "number of accesses"; if (getenv("SEE")) printf("  %u/%u\n", made, done); }
  compared++;
  if (!n && !what) return;
  if (bad++ < 6) printf("frame %d %s state %02X/%02X: %d bytes%s %s (sound writes %u/%u)\n", frame_no, when, N.ram[4], ram[4], n, list, what ? what : "", sounds[0], sounds[1]);
  if (what && !strcmp(what, "sound registers")) for (u32 k = 0, shown = 0; k < 256 && shown < 5; k++) if (last_writes[0][(sounds[0] + k) & 255] != last_writes[1][(sounds[0] + k) & 255] && sounds[0] == sounds[1]) { shown++; printf("   write %u: %06X/%06X\n", sounds[0] + k - 256, last_writes[0][(sounds[0] + k) & 255], last_writes[1][(sounds[0] + k) & 255]); }
  if (bad > 30) { printf("stopped at frame %d\n", frame_no); exit(1); }
  memcpy(ram, N.ram, sizeof ram); Nes t = N; other = t; sound[1] = sound[0]; sounds[1] = sounds[0];      /* go on from the same place, to find the next one */
}
static void answer(u32 to, void (*fn)(void)) { if (to == FOREVER) at_once = false; u32 mine = nes_touch; swap(); go_on(to); if (fn) { inside = false; if (fn == Nmi && other.ram[4] & 0x80) { u8 st = ram[4]; ram[4] = other.ram[4]; fn(); ram[4] = st; } else fn(); } swap(); nes_touch = mine; }   /* the C may be a few steps ahead, between two accesses */

extern u8 *trace_exec; static u8 ran[0x20000];
static void save_map(int n, char **v) { if (n < 4 || bad) return; FILE *f = fopen(v[3], "wb"); if (f) { fwrite(ran, 1, sizeof ran, f); fclose(f); } }
int main(int n, char **v) {
  if (n < 3 || nes_load("build/base.nes")) return 2;
  seed = atoi(v[1]); ps = (u32)seed * 2654435761u + 1; int frames = atoi(v[2]); prg = nes_prg();
  for (unsigned i = 0; i < sizeof scratch / sizeof *scratch; i++) is_scratch[scratch[i]] = 1;
  setvbuf(stdout, 0, _IOLBF, 0);
  extern u8 hook[]; extern int (*hook_fn)(u32); hook_fn = on_music; hook[15 << 13 | 0x012B] = 1;
  trace_exec = ran; nes_power(); other = N; memset(ram, 0, sizeof ram); begin(Reset);
  u32 base = nes_touch = 0; int depth = 0; u8 last_op = 0; bool over = false; u32 at_entry[8]; long speech = 0; long states[256] = { 0 };
  for (frame_no = 0; frame_no < frames; frame_no++) {
    bool idle = N.pc == IDLE;
    if (idle && !depth) { answer(FOREVER, 0); if (working) { printf("the C did not end\n"); return 3; } made = nes_touch - base; compare("end"); states[N.ram[4]]++; }
    u8 was[0x800]; memcpy(was, N.ram, sizeof was); play(frame_no);
    for (int i = 0; i < 0x800; i++) if (N.ram[i] != was[i]) ram[i] = N.ram[i];
    for (u64 f = N.frame; N.frame == f; ) {
      bool nmi = N.nmi_pending, irq = !nmi && N.irq_line && !(N.p & 4);
      if (nmi || irq) {
        bool second = irq && depth == 1 && N.pc == IDLE_IRQ;   /* the last split waits in its handler for one more interrupt, whose end returns for both */
        if (!depth) over = N.pc == IDLE;
        bool free_now = over; u8 st = N.ram[4]; u32 t = (depth ? at_entry[0] : nes_touch) - base;
        if (irq && N.sp >= 0x80 && N.sp < 0x90) masks = N.sp;  /* the stack pointer is lent to the masks of the ball: the interrupt leaves its bytes under it */
        if (depth && !second) { if (nmi && st < 0x80 && st != 2 && st != 0x46) depth = 0; else { printf("frame %d: interrupt in an interrupt, state %02X\n", frame_no, st); } }
        if (irq || (!free_now && (st & 0x80 || st == 2 || st == 0x46))) {
          if (irq) lines++; else { nested++; speech += st == 0x46; }
          at_once = irq && !free_now && last_op == 0x58;
          rom_waits = (N.pc >= 0x8BA1 && N.pc <= 0x8BA4) || (N.pc >= 0xE29A && N.pc <= 0xE29D);
          if (getenv("SEE") && frame_no >= atoi(getenv("SEE")) - 1 && frame_no <= atoi(getenv("SEE")) + 1) printf("   %s at line %d pc %04X, $4E %02X/%02X, state %02X, %u accesses, C %s, frame count %02X/%02X, waits %d, at once %d\n", irq ? "irq" : "nmi", N.line, N.pc, N.ram[0x4E], ram[0x4E], st, t, working ? "at work" : "done", N.ram[0xB], ram[0xB], rom_waits, at_once);
          answer(free_now ? FOREVER : t, irq ? Irq : Nmi);
          if (second) { nes_step(); continue; }
          at_entry[depth] = nes_touch; nes_step(); depth++;   /* the first instruction of the handler has run: php or pha */
          continue;
        }
        if (!free_now) { overruns++; working = false; memcpy(ram, N.ram, sizeof ram); other = N; sound[1] = sound[0]; sounds[1] = sounds[0]; }
        else answer(FOREVER, 0);
        base = nes_touch; begin(Nmi);
      }
      u8 op = last_op = nes_peek(N.pc);
      if (nes_step(), N.jammed) { printf("frame %d: the ROM stopped at %04X, state %02X, last event %d.%d\n", frame_no, N.pc, N.ram[4], last_rare % 14, last_rare / 14); save_map(n, v); return bad ? 1 : seed >= 100 ? 4 : 2; }
      for (int i = 0; i < apu_n; i++) heard(0, apu_log[i].addr, apu_log[i].val);
      apu_n = 0;
      if (depth && op == 0x40) { depth--; base += nes_touch - at_entry[depth]; }
    }
  }
  printf("twin seed %d: %d frames, %ld compared, %ld differ; %ld frames inside longer work (%ld of speech), %ld line interrupts, %ld overruns, %ld with stack bytes under $190; %u writes to the sound unit\n", seed, frame_no, compared, bad, nested, speech, lines, overruns, lent, sounds[0]);
  if (getenv("STATES")) { for (int i = 0; i < 256; i++) if (states[i]) printf(" %02X:%ld", i, states[i]); printf("\n"); }
  save_map(n, v);
  return bad != 0;
}
