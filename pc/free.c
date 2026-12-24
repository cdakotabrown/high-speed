/* Does a free run of the PC program stay on the original's frame?
 * Both are switched on once and get the same buttons in the same frames. Nothing is ever set equal, and the PC side learns no
 * time and no memory from the ROM's side (one exception: seeds that force things write the same bytes into both, see
 * c/tests/play.h; they are counted). After every frame:
 *   - is the frame's logic over on both sides, or on neither? If on one only, the two have parted: a difference.
 *   - if over on both: all memory but the bytes named below, the picture unit's memory, and the picture.
 * Frames in which both are in the middle of longer work (loading, speech) cannot be compared byte by byte: the C is not at the
 * same instruction. They are counted; the frame in which the work ends is compared, so no shift hides there.
 * The first difference ends the comparison of memory (from there on it is another game), and is printed with the place of
 * both sides. After it the changes of the game's state are followed for as long as both go through the same ones: "shift"
 * lines say by how many frames the PC program is behind (+) or ahead (-).
 *
 * WORK=1 also compares where the time goes: the accesses to the hardware of each frame's logic are laid side by side, and the
 * cycles between two of them are summed up by the place in the ROM. This is how the costs in c/ were found; it checks nothing.
 * The second line says how much of the run was play: frames in the menu prove little.
 * usage: pcfree <seed> <frames>      exit code 0: no difference */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../tools/emu/nes.h"
#include "../c/game.h"
#include "console.h"
extern Nes N; extern u8 chr_rom[], nes_screen[]; extern int render, apu_n;
extern void (*nes_reg_fn)(u16 a, u8 v, int write, u32 off);
int nes_load(const char *), nes_step(void); void nes_power(void); u8 nes_peek(u16); const u8 *nes_prg(void);
#include "../c/tests/play.h"
enum { IDLE = 0xFA70, IDLE_IRQ = 0xFFAD };

/* ---- one frame's logic ("work") on each side: when it began and ended, and its accesses to the hardware ---- */
typedef struct { u16 a; u8 v, w; u32 pc; long t; void *c; u32 far; } Access;   /* pc: place in the ROM; c: place in the C (an address for addr2line) */
typedef struct { int from, to, line; u8 state0, state1, dropped; long cycles, handlers, in_handlers; int n, hn; Access *acc, *hacc; long no; } Work;   /* hacc: the accesses of the interrupts that came during it */
enum { MAX_ACC = 1 << 20, RING = 64 };
static Work done[2][RING]; static long made[2];               /* finished work of the ROM (0) and the C (1) */
static Work cur[2]; static Access *buf[2], *hbuf[2]; static bool on[2]; static long began[2];
static int now; static bool keep;                             /* WORK=1 */
static void open_work(int who, u8 state, long cycles) {
  cur[who] = (Work){ .from = now, .state0 = state }; began[who] = cycles; on[who] = true;
}
static void close_work(int who, u8 state, long cycles, long in_handlers, bool dropped) {
  if (!on[who]) return;
  Work *w = &cur[who]; w->to = now; w->line = who ? con.line : N.line; w->state1 = state; w->cycles = cycles - began[who]; w->in_handlers = in_handlers; w->dropped = dropped; w->no = made[who];
  Work *d = &done[who][made[who]++ % RING]; free(d->acc); free(d->hacc); *d = *w; d->acc = d->hacc = 0;
  if (keep && w->n) { d->acc = malloc(sizeof(Access) * (size_t)w->n); memcpy(d->acc, buf[who], sizeof(Access) * (size_t)w->n); }
  if (keep && w->hn) { d->hacc = malloc(sizeof(Access) * (size_t)w->hn); memcpy(d->hacc, hbuf[who], sizeof(Access) * (size_t)w->hn); }
  on[who] = false;
}
static u32 far_now;
static void access_at(int who, bool handler, u16 a, u8 v, int write, u32 pc, long t, void *from) {
  Work *w = &cur[who];
  if (!keep || !on[who] || w->n >= MAX_ACC || w->hn >= MAX_ACC) return;
  static u8 select[2];                                         /* the C has no program banks: registers 6 and 7 of the mapper are not laid side by side */
  if (write && (a & 0xE001) == 0x8000) { select[who] = v; if ((v & 7) >= 6) return; }
  if (write && (a & 0xE001) == 0x8001 && (select[who] & 7) >= 6) return;
  Access *b = handler ? hbuf[who] : buf[who]; int *n = handler ? &w->hn : &w->n;
  if (!write && a == 0x2002 && *n && b[*n - 1].a == 0x2002 && !b[*n - 1].w) { b[*n - 1].t = t; return; }   /* a loop that waits for the blank is one access */
  b[(*n)++] = (Access){ a, v, (u8)write, pc, t, from, who ? 0 : far_now };
}
/* the ROM's side */
static int depth; static long r_handlers, r_since, r_handler_n;
/* far_now: F:FE86, the first access of a call into another bank: who calls (16 bits), which bank (4), which entry (8) */
static int reg_shown = -1;
static void rom_access(u16 a, u8 v, int write, u32 off) {
  far_now = off == (15u << 13 | 0x1E86) ? (u32)(N.ram[0x101 + N.sp] | N.ram[0x102 + N.sp] << 8) << 12 | (u32)(N.y & 15) << 8 | N.ram[0x10] : 0;
  if (a == reg_shown && (!depth || getenv("REGALL"))) printf("reg ROM frame %d line %d state %02X %04X=%02X: %ld cycles into the work\n", now, N.line, N.ram[4], a, v, (long)N.cycles - began[0] - (depth ? 0 : r_handlers));   /* REG=4015: when is it reached? */
  if (!depth) access_at(0, false, a, v, write, off, (long)N.cycles - began[0] - r_handlers, 0); else access_at(0, true, a, v, write, off, r_handlers + (long)N.cycles - r_since, 0);
}
static bool rom_idle(void) { return N.pc == IDLE && !depth && !on[0]; }
static long overruns[2]; static u8 over_state[256];
/* PROF=F:F9B2=ClearGameMemory:6,...: how long a routine of the ROM takes from its first instruction to the end of its rts, without
 * the interrupts that fall into it, next to the time that the C function spends, call by call in the order of the calls. The
 * number after the colon is what the C function has more by its own rules (6: its jsr). The C is built with
 * -finstrument-functions for this; tools/free.sh turns the names into addresses. PROFV=1 prints every call of the ROM. */
enum { CALLS = 1 << 16 };
typedef struct { u32 off; void *fn; int more; long n[2]; int *took[2]; u8 (*reg)[3]; int *frame; } Prof;
static Prof prof[64]; static int n_prof; static struct { int k; u8 sp, a, x, y; long t; } calls[64]; static int n_calls; static long r_handlers_all;
u32 nes_prg_off(u16);
static int prof_state = -1;                                    /* PROFST=FF: only calls made in this state (loading) */
static void prof_before(void) {
  if (N.pc < 0x8000 || n_calls == 64 || (prof_state >= 0 && N.ram[4] != prof_state)) return;
  u32 off = nes_prg_off(N.pc);
  for (int k = 0; k < n_prof; k++) if (prof[k].off == off) { calls[n_calls].k = k; calls[n_calls].sp = N.sp; calls[n_calls].a = N.a; calls[n_calls].x = N.x; calls[n_calls].y = N.y; calls[n_calls++].t = (long)N.cycles - r_handlers_all; }
}
static void prof_after(u8 op) {
  if (op != 0x60 || !n_calls || (u8)(calls[n_calls - 1].sp + 2) != N.sp) return;
  n_calls--; Prof *p = &prof[calls[n_calls].k]; long t = (long)N.cycles - r_handlers_all - calls[n_calls].t;
  if (p->n[0] < CALLS) { p->took[0][p->n[0]] = (int)t; p->reg[p->n[0]][0] = calls[n_calls].a; p->reg[p->n[0]][1] = calls[n_calls].x; p->reg[p->n[0]][2] = calls[n_calls].y; p->frame[p->n[0]] = now; p->n[0]++; }
  if (getenv("PROFV")) printf("  frame %d %X:%04X A %02X X %02X Y %02X: %ld\n", now, p->off >> 13, p->off & 0x1FFF, calls[n_calls].a, calls[n_calls].x, calls[n_calls].y, t);
}
static struct { int k; long t; } c_calls[64]; static int n_c_calls;
#define QUIET __attribute__((no_instrument_function))
QUIET static long c_clock(void) { return (long)(con.cycles - (con.depth ? 0 : con.handler_cycles)); }
QUIET void __cyg_profile_func_enter(void *fn, void *site) { (void)site; if (prof_state >= 0 && ram[4] != prof_state) return; for (int k = 0; k < n_prof; k++) if (prof[k].fn == fn && n_c_calls < 64) { c_calls[n_c_calls].k = k; c_calls[n_c_calls++].t = c_clock(); } }
QUIET void __cyg_profile_func_exit(void *fn, void *site) {
  (void)site; if (!n_c_calls || prof[c_calls[n_c_calls - 1].k].fn != fn) return;
  n_c_calls--; Prof *p = &prof[c_calls[n_c_calls].k]; if (p->n[1] < CALLS) p->took[1][p->n[1]++] = (int)(c_clock() - c_calls[n_c_calls].t);
}
static void prof_report(void) {
  for (int i = 0; i < n_prof; i++) {
    Prof *p = &prof[i]; long n = p->n[0] < p->n[1] ? p->n[0] : p->n[1], other = 0, least = 1 << 30, most = -(1 << 30); int shown = 0;
    for (long k = 0; k < n; k++) { int d = p->took[0][k] + p->more - p->took[1][k]; if (d) other++; if (d < least) least = d; if (d > most) most = d; }
    printf("%X:%04X: calls %ld / %ld, %ld of them take another time, the ROM %+ld to %+ld cycles more\n", p->off >> 13, p->off & 0x1FFF, p->n[0], p->n[1], other, n ? least : 0, n ? most : 0);
    for (long k = 0; k < n && shown < (getenv("SHOW") ? atoi(getenv("SHOW")) : 6); k++) { int d = p->took[0][k] + p->more - p->took[1][k]; if (d) { shown++; printf("    call %ld, frame %d, A %02X X %02X Y %02X: ROM %d and %d, C %d (%+d)\n", k, p->frame[k], p->reg[k][0], p->reg[k][1], p->reg[k][2], p->took[0][k], p->more, p->took[1][k], d); } }
  }
}
static int at_pc;
static int rom_frame(void) {
  int g = 0;
  for (u64 f = N.frame; N.frame == f || N.line == 240; ) {     /* to the line of the blank interrupt: what is not over there is not over in time */
    bool nmi = N.nmi_pending, irq = !nmi && N.irq_line && !(N.p & 4); u8 st = N.ram[4];
    if (nmi && !on[0]) { r_handlers = 0; depth = 0; open_work(0, st, (long)N.cycles); }
    else if (nmi && !(st & 0x80) && st != 2 && st != 0x46) {   /* the last frame's logic is not over: the original sets its stack back and begins the next */
      overruns[0]++; over_state[st]++; close_work(0, st, (long)N.cycles, r_handlers, true); r_handlers = 0; depth = 0; open_work(0, st, (long)N.cycles);
    } else if ((nmi || irq) && !(irq && depth && N.pc == IDLE_IRQ)) { if (!depth++) { r_since = (long)N.cycles; r_handler_n++; cur[0].handlers++; } }
    u8 op = nmi || irq ? 0 : nes_peek(N.pc);
    if (at_pc && N.pc == at_pc && !depth && !(nmi || irq)) printf("at %04X: frame %d, state %02X, line %d, %ld cycles into the work\n", at_pc, now, st, N.line, (long)N.cycles - began[0] - r_handlers);   /* AT=<address>: when does the ROM get there? */
    if (n_prof && !(nmi || irq)) prof_before();
    nes_step(); if (N.jammed) return 1; if (++g > 400000) return 2;
    if (op == 0x40 && depth && !--depth) { r_handlers += (long)N.cycles - r_since; r_handlers_all += (long)N.cycles - r_since; }
    if (n_prof) prof_after(op);
    if (N.pc == IDLE && !depth && on[0]) close_work(0, N.ram[4], (long)N.cycles, r_handlers, false);
  }
  return 0;
}
/* the C's side: the console says when a frame's logic begins (work_no) and whether an interrupt is being served (depth) */
static uint64_t c_no; static long c_late;
static void c_end(void) { int line = con.line; con.line = con.work_line; close_work(1, ram[4], (long)con.work_ended, (long)con.handler_cycles - cur[1].in_handlers, false); con.line = line; }
static void c_look(void) {
  if (con.work_no != c_no) {                                   /* a new one has begun; if the old one never ended, it was dropped */
    if (on[1]) { if (c_no && !con.busy) c_end(); else { close_work(1, ram[4], (long)con.work_began, (long)con.handler_cycles - cur[1].in_handlers, true); overruns[1]++; } }
    c_no = con.work_no; open_work(1, ram[4], (long)con.work_began); cur[1].in_handlers = (long)con.handler_cycles;
  } else if (!con.busy && on[1]) c_end();
}
void __real_hw_write(u16 a, u8 v); u8 __real_hw_read(u16 a);
static void c_access(u16 a, u8 v, int write, void *from) {
  c_look(); long h = (long)con.handler_cycles - cur[1].in_handlers;
  if (a == reg_shown && (!con.depth || getenv("REGALL"))) printf("reg C   frame %d line %d state %02X %04X=%02X: %ld cycles into the work\n", now, con.line, ram[4], a, v, (long)con.cycles - began[1] - (con.depth ? 0 : h));
  if (!con.depth) access_at(1, false, a, v, write, 0, (long)con.cycles - began[1] - h, from); else access_at(1, true, a, v, write, 0, h + (long)(con.cycles - con.handler_began), from);
}
void __wrap_hw_write(u16 a, u8 v) { __real_hw_write(a, v); c_access(a, v, 1, __builtin_return_address(0)); }
u8 __wrap_hw_read(u16 a) { u8 v = __real_hw_read(a); c_access(a, v, 0, __builtin_return_address(0)); return v; }
static void c_frame(void) {
  static int16_t noise[SOUND_MAX];
  con_frame(); con_sound(noise, SOUND_MAX); c_look();
  if (!con.busy && on[1]) c_end();
}

/* ---- where the time goes (WORK=1) ---- */
typedef struct { u32 from, to; long n, rom, c; int first; u16 reg; void *at; long least, most; } Pair;
typedef struct { Pair pairs[8192]; int n; Pair only[2][512]; int n_only[2]; long least, most, last; } Table;   /* least, most, last: how far the ROM is ahead (+) at an access */
static const char *place(u32 off) { static char s[4][16]; static int k; k = (k + 1) & 3; if (!off) return "start"; sprintf(s[k], "%X:%04X", off >> 13, (off >> 13 == 15 ? 0xE000 : off >> 13 == 14 ? 0x8000 : off >> 13 & 1 ? 0xC000 : 0xA000) | (off & 0x1FFF)); return s[k]; }
static bool alike(const Access *a, const Access *b) { return a->a == b->a && a->w == b->w; }
static void lonely(Table *t, int who, const Access *a, void *next) {
  Pair *p = t->only[who]; int k = 0, n = t->n_only[who];
  while (k < n && (who ? p[k].at != a->c : p[k].to != a->pc || p[k].from != a->far || p[k].at != next)) k++;
  if (k == n) { if (n == 512) return; p[k] = (Pair){ .to = a->pc, .reg = a->a, .at = who ? a->c : next, .from = a->far }; t->n_only[who]++; }
  p[k].n++;
}
static int show_each;                                          /* EACH=n: the first n gaps that differ, one by one */
/* lays the accesses of both sides side by side; one that the other side does not have is skipped and counted */
static void lay(Table *t, const Access *ra, int rn, long rend, const Access *ca, int cn, long cend) {
  int i = 0, j = 0, pi = -1, pj = -1; t->least = t->most = 0; t->last = rend - cend;
  while (i < rn && j < cn) {
    if (!alike(&ra[i], &ca[j])) {
      int best = 99, bi = 0, bj = 0;
      for (int di = 0; di < 12 && i + di < rn; di++) for (int dj = 0; dj < 12 && j + dj < cn; dj++)
        if (di + dj < best && alike(&ra[i + di], &ca[j + dj]) && (i + di + 1 >= rn || j + dj + 1 >= cn || alike(&ra[i + di + 1], &ca[j + dj + 1]))) { best = di + dj; bi = di; bj = dj; }
      if (best == 99) { bi = bj = 1; }
      for (int k = 0; k < bi; k++) lonely(t, 0, &ra[i + k], j + bj < cn ? ca[j + bj].c : 0);
      for (int k = 0; k < bj; k++) lonely(t, 1, &ca[j + k], 0);
      i += bi; j += bj; continue;
    }
    u32 from = pi >= 0 ? ra[pi].pc : 0, to = ra[i].pc; int k = 0;
    while (k < t->n && (t->pairs[k].from != from || t->pairs[k].to != to)) k++;
    if (k == t->n) { if (t->n == 8192) break; t->pairs[t->n++] = (Pair){ from, to, 0, 0, 0, i, ra[i].a, ca[j].c, 1 << 30, -(1 << 30) }; }
    long dr = ra[i].t - (pi >= 0 ? ra[pi].t : 0), dc = ca[j].t - (pj >= 0 ? ca[pj].t : 0); Pair *q = &t->pairs[k];
    q->n++; q->rom += dr; q->c += dc; if (dr - dc < q->least) q->least = dr - dc; if (dr - dc > q->most) q->most = dr - dc;
    if (show_each && dr != dc && show_each-- > 0) printf("      #%d %s -> %s %04X: ROM %ld C %ld (%+ld)\n", i, place(from), place(to), ra[i].a, dr, dc, dr - dc);
    long ahead = ra[i].t - ca[j].t; if (ahead < t->least) t->least = ahead; if (ahead > t->most) t->most = ahead;
    pi = i++; pj = j++;
  }
  for (; i < rn; i++) lonely(t, 0, &ra[i], 0);
  for (; j < cn; j++) lonely(t, 1, &ca[j], 0);
  int k = 0; u32 from = pi >= 0 ? ra[pi].pc : 0;
  while (k < t->n && (t->pairs[k].from != from || t->pairs[k].to != 1)) k++;                 /* to = 1: the end of the work */
  if (k == t->n && t->n < 8192) t->pairs[t->n++] = (Pair){ from, 1, 0, 0, 0, rn, 0, 0, 1 << 30, -(1 << 30) };
  if (k < t->n) { long dr = rend - (pi >= 0 ? ra[pi].t : 0), dc = cend - (pj >= 0 ? ca[pj].t : 0); Pair *q = &t->pairs[k]; q->n++; q->rom += dr; q->c += dc; if (dr - dc < q->least) q->least = dr - dc; if (dr - dc > q->most) q->most = dr - dc; }
}
static void where_time_goes(Table *t, Table *h, const Work *r, const Work *c) {
  lay(t, r->acc, r->n, r->cycles - r->in_handlers, c->acc, c->n, c->cycles - c->in_handlers); lay(h, r->hacc, r->hn, r->in_handlers, c->hacc, c->hn, c->in_handlers);
}
static void head(const Work *r, const Work *c) {
  printf("  work %ld, state %02X -> %02X, frames %d-%d / %d-%d, ends in line %d / %d%s%s: cycles %ld / %ld (%+ld), of these in %ld / %ld interrupts %ld / %ld (%+ld); accesses %d / %d\n",
    r->no, r->state0, r->state1, r->from, r->to, c->from, c->to, r->line, c->line, r->dropped ? ", ROM dropped it" : "", c->dropped ? ", C dropped it" : "", r->cycles, c->cycles, r->cycles - c->cycles, r->handlers, c->handlers, r->in_handlers, c->in_handlers, r->in_handlers - c->in_handlers, r->n, c->n);
}
static void print_table(const Table *t) {
  int limit = getenv("MIN") ? atoi(getenv("MIN")) : 30;
  for (int k = 0; k < t->n; k++) { const Pair *p = &t->pairs[k]; if (labs(p->rom - p->c) >= limit)
    printf("    #%-6d %s -> %s %04X: %ld times, ROM %ld C %ld (%+ld, each %+ld to %+ld) @%p\n", p->first, place(p->from), p->to == 1 ? "end" : place(p->to), p->reg, p->n, p->rom, p->c, p->rom - p->c, p->least, p->most, p->at); }
  for (int k = 0; k < t->n_only[0]; k++) { const Pair *p = &t->only[0][k]; printf("    only the ROM: %04X at %s, %ld times, before the C's @%p", p->reg, place(p->to), p->n, p->at); if (p->from) printf(": call from %04X into %X:A0%02X", p->from >> 12, p->from >> 8 & 15, p->from & 255); printf("\n"); }
  for (int k = 0; k < t->n_only[1]; k++) printf("    only the C: %04X @%p, %ld times\n", t->only[1][k].reg, t->only[1][k].at, t->only[1][k].n);
}
static Table one, one_h, total, total_h;

/* ---- comparing ---- */
/* Left out, as in c/tests/twin.c and pc/test.c, reasons in docs/DECISIONS.md 4: scratch bytes that nobody reads before writing
 * them, and the stack, which the C does not have. */
static const u16 scratch[] = { 0x01, 0x10, 0x11, 0x2C, 0x2D, 0x2E, 0x2F, 0x30, 0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x37, 0x3A, 0x3B, 0x26, 0x27, 0x28, 0x29, 0x2A, 0x2B, 0x3E, 0x3F, 0x40, 0x41, 0x45, 0x46, 0x186, 0x187, 0x52 };
static u8 leave[0x800];
/* Left out as in the twin (c/tests/twin.c): on the best ten, the colours of a row that no entry of this game uses are what the
 * sound player and others left in $34-$37, which the C does not keep. They are counted, nothing is copied to the C. */
static long unused_colours;
static bool unused(int i) {
  static const u16 at[] = { 0x395, 0x396, 0x39D, 0x39E };
  if (N.ram[4] != 0x3E || ram[4] != 0x3E) return false;
  for (int k = 0; k < 4; k++) if (i == at[k] && !(N.ram[0x128 + k] & 0x80) && !(ram[0x128 + k] & 0x80)) { unused_colours += N.ram[i] != ram[i]; return true; }
  return false;
}
static int memory(char *list) { int n = 0; *list = 0; for (int i = 0; i < 0x800; i++) if (!leave[i] && N.ram[i] != ram[i] && !unused(i) && n++ < 6) sprintf(list + strlen(list), " %03X:%02X/%02X", i, N.ram[i], ram[i]); return n; }
static bool after_ten;
static bool colours_differ(void) {                             /* the unused colours of the best ten are in the picture unit as well */
  static const u8 at[] = { 6, 7, 14, 15 };
  for (int i = 0; i < 32; i++) if (con.palette[i] != N.palette[i]) {
    bool left = false;
    for (int k = 0; k < 4; k++) if (i == at[k] && (N.ram[4] == 0x3E || after_ten) && !(N.ram[0x128 + k] & 0x80) && !(ram[0x128 + k] & 0x80)) left = true;   /* and until the next screen has sent its own: one frame */
    if (!left) return true;
  }
  return false;
}
static const char *unit(void) {
  return memcmp(con.nt, N.nt, sizeof con.nt) ? "name tables" : memcmp(con.chr_ram, N.chr_ram, sizeof con.chr_ram) ? "tile memory" : colours_differ() ? "colours" : memcmp(con.oam, N.oam, 256) ? "sprites" : 0;
}
typedef struct { int frame; u8 state; } Change;
enum { MAX_CHANGES = 1 << 16 };
static Change changes[2][MAX_CHANGES]; static int n_changes[2];
static void follow(int who, u8 state) { int n = n_changes[who]; if ((!n || changes[who][n - 1].state != state) && n < MAX_CHANGES) { changes[who][n] = (Change){ now, state }; n_changes[who]++; } }

static struct { long n, other, least, most; } sums[0x10001]; static bool sum;
static void picture_diff(int now) {                            /* PIC=n: where the first n pictures differ */
  int w = (int)(sizeof con_screen / sizeof con_screen[0] / 240), rows = 0, y0 = -1, x0 = -1, y1 = -1, n = 0;
  for (int y = 0; y < 240; y++) { int d = 0; for (int x = 0; x < w; x++) if (con_screen[y * w + x] != nes_screen[y * w + x]) { d++; if (y0 < 0) { y0 = y; x0 = x; } } if (d) { rows++; y1 = y; n += d; } }
  printf("picture %d (state %02X): %d pixels in %d lines, first line %d from x %d, last line %d\n", now, ram[4], n, rows, y0, x0, y1);
}
/* Seeds from 1000: a player that aims, and starts a new game when one is over. It looks at the ROM's memory as a person looks at
 * the screen, and only presses buttons; both sides get the same ones. The unforced seeds of play.h play one short game and then
 * stand in the menu. */
static void aim(int f) {
  static int left, held, pull, hit; const u8 *r = N.ram; u8 st = r[4]; int b = 0;
  if (st >= 0x06 && st < 0x1C) { N.pad[0] = f > 1200 && f % 90 < 3 ? 8 : 0; return; }
  if (st >= 0x34 && st < 0x3A) { N.pad[0] = f % 40 < 3 ? 8 : 0; return; }
  if (st) { if (left-- <= 0) { held = prnd() % 3 ? 0 : 1 << prnd() % 8; if (held & 0x0C) held = 1; left = 2 + prnd() % 12; } N.pad[0] = held; return; }
  bool waits = false, near[2] = { false, false };
  for (int i = 0; i < 3; i++) {
    if (r[0x408 + i]) continue;
    if (!r[0x3F6 + i]) waits |= !r[0x3FC + i];
    else if (r[0x3D5 + i] == 1 && r[0x3D2 + i] >= 0xC0) { u8 x = r[0x3C3 + i]; if (x >= 0x58 && x < 0x74) near[0] = true; if (x >= 0x7C && x < 0x98) near[1] = true; }
  }
  if (waits && !pull) pull = 20 + prnd() % 60;                 /* pulls the plunger, and lets go for a while */
  if (pull > 0) { if (--pull) b |= 1; else pull = -40; } else if (pull < 0) pull++;
  if (hit > 0) hit--; else if ((near[0] || near[1]) && prnd() % 100 < 30) hit = 8;      /* not always at the same moment */
  if (hit > 2) b |= near[0] ? 64 : near[1] ? 1 : held & 65;
  held = b & 65; if (prnd() % 400 == 0) b |= prnd() & 1 ? 2 : 4;                            /* a push now and then */
  N.pad[0] = (u8)b;
}
static struct { int play, games, multiball; u8 phase; } seen;

int main(int c, char **v) {
  if (c < 3 || nes_load("build/base.nes")) return 2;
  seed = atoi(v[1]); int frames = atoi(v[2]); ps = (u32)seed * 2654435761u + 1; render = 1; if (getenv("PROFST")) prof_state = (int)strtol(getenv("PROFST"), 0, 16); if (getenv("REG")) reg_shown = (int)strtol(getenv("REG"), 0, 16); at_pc = getenv("AT") ? (int)strtol(getenv("AT"), 0, 16) : 0; sum = getenv("SUM") != 0; keep = sum || getenv("WORK") != 0; bool all = getenv("WORK") && atoi(getenv("WORK")) > 1;
  for (unsigned i = 0; i < sizeof scratch / sizeof *scratch; i++) leave[scratch[i]] = 1;
  for (int i = 0x180; i < 0x200; i++) leave[i] = 1;            /* the original's stack, the masks of the ball under it are lent */
  for (int i = 0x100; i < 0x110; i++) leave[i] = 1;            /* its start at the power switch */
  for (int i = 0; i < 2; i++) { buf[i] = malloc(sizeof(Access) * MAX_ACC); hbuf[i] = malloc(sizeof(Access) * MAX_ACC); }
  for (const char *q = getenv("PROF"); q && *q && n_prof < 64; q = strchr(q, ',') ? strchr(q, ',') + 1 : "") {
    unsigned b, a; unsigned long fn = 0; int more = 0; if (sscanf(q, "%x:%x=%lx:%d", &b, &a, &fn, &more) < 2) continue;
    Prof *p = &prof[n_prof++]; p->off = b << 13 | (a & 0x1FFF); p->fn = (void *)fn; p->more = more;
    p->took[0] = malloc(sizeof(int) * CALLS); p->took[1] = malloc(sizeof(int) * CALLS); p->reg = malloc(3 * CALLS); p->frame = malloc(sizeof(int) * CALLS);
  }
  nes_reg_fn = rom_access; con_frame_line = 241; nes_power(); con_power(nes_prg(), chr_rom);
  open_work(0, 0, 0); open_work(1, 0, 0);                      /* the start at the power switch is work as well */
  char list[200]; long same = 0, both_busy = 0, forced = 0, other_pictures = 0, pictures = 0, shown = 0; int first = -1, first_picture = -1; long looked = 0, other = 0; int last = -1;
  for (now = 0; now < frames; now++) {
    u8 was[0x800]; memcpy(was, N.ram, sizeof was); if (seed >= 1000) aim(now); else play(now);
    { static u8 before; u8 st = N.ram[4] & 0x7F; if (!st) { seen.play++; if (N.ram[0xAC] > seen.phase && N.ram[0xAC] < 16) seen.phase = N.ram[0xAC]; seen.multiball += N.ram[0xAC] >= 7; } if (st == 0x3A && before != 0x3A) seen.games++; before = st; }
    for (int i = 0; i < 0x800; i++) if (N.ram[i] != was[i]) { ram[i] = N.ram[i]; forced++; }
    con.pad[0] = N.pad[0];
    { static int ten; u8 st = N.ram[4]; if (st == 0x3E) ten = 2; else if (st != 0xFF && ten) ten--; after_ten = ten > 0; }
    int e = rom_frame(); if (e) { printf("frame %d: the ROM stopped (%d) at %04X, state %02X\n", now, e, N.pc, N.ram[4]); break; }
    c_frame();
    follow(0, N.ram[4]); follow(1, ram[4]);
    while (keep && looked < made[0] && looked < made[1]) {     /* the same piece of work is over on both sides */
      Work *r = &done[0][looked % RING], *w = &done[1][looked % RING]; looked++;
      bool differs = r->from != w->from || r->to != w->to || r->dropped != w->dropped;
      if (sum) {                                               /* SUM=1: by the state before and after, how far the cycles of the pieces of work are apart */
        int k = r->state0 << 8 | r->state1; long d = r->cycles - w->cycles; if (r->state0 != w->state0 || r->state1 != w->state1 || differs) k = 0x10000;
        if (!sums[k].n++) sums[k].least = sums[k].most = d;
        if (d < sums[k].least) sums[k].least = d;
        if (d > sums[k].most) sums[k].most = d;
        if (d) sums[k].other++;
        continue;
      }
      if (!all && shown < (getenv("SHOW") ? atoi(getenv("SHOW")) : 1)) {
        one.n = one.n_only[0] = one.n_only[1] = one_h.n = one_h.n_only[0] = one_h.n_only[1] = 0; where_time_goes(&one, &one_h, r, w);
        long gap = labs(r->cycles - w->cycles); int limit = getenv("GAP") ? atoi(getenv("GAP")) : getenv("ONLY") ? 1 : 1 << 30;
        if (getenv("ONLY") && strtol(getenv("ONLY"), 0, 16) != (r->state0 << 8 | r->state1)) gap = 0, differs = false, one.n_only[0] = one.n_only[1] = one_h.n_only[0] = one_h.n_only[1] = 0;
        if (differs || gap >= limit || one.n_only[0] || one.n_only[1] || one_h.n_only[0] || one_h.n_only[1]) { shown++; head(r, w); if (getenv("EACH")) { static Table e1, e2; e1.n = e1.n_only[0] = e1.n_only[1] = e2.n = e2.n_only[0] = e2.n_only[1] = 0; show_each = atoi(getenv("EACH")); where_time_goes(&e1, &e2, r, w); show_each = 0; } printf("    the ROM is ahead by %+ld to %+ld cycles, at the end %+ld; in interrupts %+ld to %+ld, at the end %+ld\n", one.least, one.most, one.last, one_h.least, one_h.most, one_h.last); print_table(&one); printf("   in its interrupts:\n"); print_table(&one_h); }
      }
      if (all && (r->to > r->from || differs || atoi(getenv("WORK")) > 2)) { head(r, w); where_time_goes(&total, &total_h, r, w); }
    }
    bool ri = rom_idle(), ci = !con.busy;
    if (!ri && !ci) { both_busy++; continue; }
    int m = 0; const char *u = 0; *list = 0;
    if (ri && ci) { m = memory(list); u = unit(); pictures++; if (memcmp(con_screen, nes_screen, sizeof con_screen)) { other_pictures++; if (first_picture < 0) first_picture = now; if (getenv("PIC") && other_pictures <= atoi(getenv("PIC"))) picture_diff(now); } }
    if (ri != ci || m || u) {
      other++; last = now; if (first >= 0) continue;
      first = now;
      printf("frame %d: first difference. ROM: state %02X, %s, at %04X line %d. C: state %02X, %s, line %d, %d accesses into its work.", now, N.ram[4], ri ? "frame over" : "at work", N.pc, N.line, ram[4], ci ? "frame over" : "at work", con.line, cur[1].n);
      if (ri && ci) printf(" %d bytes%s%s%s", m, list, u ? "; picture unit: " : "", u ? u : "");
      if (u && !strcmp(u, "sprites")) for (int i = 0, n = 0; i < 256 && n < 6; i++) if (con.oam[i] != N.oam[i]) { n++; printf(" %02X:%02X/%02X", i, N.oam[i], con.oam[i]); }
      printf("\n");
      continue;
    }
    same++;
  }
  prof_report();
  if (all) { printf("all longer work together:\n"); print_table(&total); printf("in its interrupts:\n"); print_table(&total_h); }
  int lag = 0, shifts = 0, k = 0, n = n_changes[0] < n_changes[1] ? n_changes[0] : n_changes[1];
  for (; k < n && changes[0][k].state == changes[1][k].state; k++) {
    int l = changes[1][k].frame - changes[0][k].frame;
    if (l != lag) { if (shifts++ < 40) printf("shift: state %02X begins at frame %d in the ROM, %d in the C: %+d (was %+d)\n", changes[0][k].state, changes[0][k].frame, changes[1][k].frame, l, lag); lag = l; }
  }
  if (k < n) printf("from change %d of the state on they are different games: ROM %02X at frame %d, C %02X at frame %d\n", k, changes[0][k].state, changes[0][k].frame, changes[1][k].state, changes[1][k].frame);
  printf("free seed %d: %d frames, %ld the same, %ld differ, first at %d, last at %d; %ld in longer work on both sides, not compared; %d changes of state followed, %d shifts, at the end %+d; "
    "pictures: %ld of %ld differ, first at %d; frames dropped: ROM %ld, C %ld; %ld bytes forced; %ld unused colours of the best ten left out\n", seed, now, same, other, first, last, both_busy, k, shifts, lag, other_pictures, pictures, first_picture, overruns[0], overruns[1], forced, unused_colours);
  printf("free seed %d: of these %d frames of play, %d games ended, highest phase %d, %d frames of multiball\n", seed, seen.play, seen.games, seen.phase, seen.multiball);
  if (sum) for (int k = 0; k <= 0x10000; k++) {
    if (k < 0x10000 && sums[k].other) printf("  state %02X -> %02X: %ld of %ld take another time, the ROM %+ld to %+ld cycles more\n", k >> 8, k & 255, sums[k].other, sums[k].n, sums[k].least, sums[k].most);
    if (k == 0x10000 && sums[k].n) printf("  %ld pieces of work are in other frames or states\n", sums[k].n);
  }
  if (getenv("STATES")) { printf("dropped in the ROM by state:"); for (int i = 0; i < 256; i++) if (over_state[i]) printf(" %02X:%d", i, over_state[i]); printf("\n"); }
  (void)c_late;
  return other || shifts || k < n || other_pictures || overruns[0] != overruns[1];   /* 1: not the same game frame by frame */
}
