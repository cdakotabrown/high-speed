#include "nes.h"
#include <string.h>
#include <stdio.h>
Nes N;
u8 prg[PRG_SIZE], chr_rom[CHR_SIZE];
u8 cov[PRG_SIZE];              /* COV_* per PRG byte */
u8 cov_slot[PRG_SIZE];         /* bit n: executed while mapped at $8000 + n*$2000 */
u8 ram_exec;                   /* set if code ran from RAM */
int render = 0;                /* draw into nes_screen: colour numbers */
u8 nes_screen[256 * 240];
/* logs */
#define MAXLOG 65536
Write apu_log[MAXLOG]; int apu_n;
/* watch: called for each instruction whose PRG offset is flagged */
u8 hook[PRG_SIZE]; int (*hook_fn)(u32 off);
/* RAM write watch */
u8 wwatch[0x800]; void (*wwatch_fn)(u16 a, u8 v, u32 off);
static u32 cur_off;
u8 *trace_write;               /* if set: a byte is set for each RAM address that is written */
u32 trace_list[PRG_SIZE]; int trace_n;   /* the same as a list */
u8 *trace_exec;                /* if set: a byte is set for each instruction that starts at a PRG offset */
/* where control went: for each jsr/jmp/jmp() site up to 48 targets (PRG offset + 1) */
#define EDGES 48
u32 edge[PRG_SIZE][EDGES];

int flat_irq; u64 irq_due;   /* flat mode, on request: the title's wave (F:E2AD) gets its line interrupt */
static int flat;               /* flat mode: run a routine with no ppu/irq timing */

static u32 prg_off(u16 a) {
  int slot = (a >> 13) & 3, b;
  int mode = N.bank_select >> 6 & 1;
  switch (slot) {
    case 0: b = mode ? 14 : N.reg[6]; break;
    case 1: b = N.reg[7]; break;
    case 2: b = mode ? N.reg[6] : 14; break;
    default: b = 15;
  }
  return (u32)(b & 15) << 13 | (a & 0x1FFF);
}
u32 nes_prg_off(u16 a) { return a >= 0x8000 ? prg_off(a) : 0xFFFFFFFF; }
static int chr_bank(u16 a) {
  int m = N.bank_select >> 7 ? 4 : 0, s = (a >> 10) ^ m;
  switch (s) {
    case 0: return N.reg[0] & 0xFE; case 1: return N.reg[0] | 1;
    case 2: return N.reg[1] & 0xFE; case 3: return N.reg[1] | 1;
    default: return N.reg[s - 2];
  }
}
static u8 *chr_ptr(u16 a, int *ram) {
  int b = chr_bank(a & 0x1FFF);
  *ram = b >> 6 & 1;
  if (*ram) return &N.chr_ram[(b & 7) << 10 | (a & 0x3FF)];
  return &chr_rom[(b & 63) << 10 | (a & 0x3FF)];
}
static int nt_index(u16 a) {
  return N.mirroring & 1 ? ((a & 0x800) >> 1 | (a & 0x3FF)) : (a & 0x7FF);   /* 1 = horizontal */
}
static u8 ppu_read(u16 a) {
  a &= 0x3FFF; int r;
  if (a < 0x2000) return *chr_ptr(a, &r);
  if (a < 0x3F00) return N.nt[nt_index(a)];
  a &= 31; if ((a & 0x13) == 0x10) a &= 15;
  return N.palette[a];
}
static void ppu_write(u16 a, u8 v) {
  a &= 0x3FFF; int r;
  if (a < 0x2000) { u8 *p = chr_ptr(a, &r); if (r) *p = v; return; }
  if (a < 0x3F00) { N.nt[nt_index(a)] = v; return; }
  a &= 31; if ((a & 0x13) == 0x10) a &= 15;
  N.palette[a] = v & 63;
}
u8 nes_ppu_read(u16 a) { return ppu_read(a); }
static int rendering(void) { return N.mask & 0x18; }

void (*nes_reg_fn)(u16 a, u8 v, int write, u32 off);   /* if set: called for each access to a register of the console or the mapper (pc/free.c) */
u8 nes_pad_taken; u32 nes_touch;                  /* accesses to $2007 and writes to $4000-$4017: how far a long piece of work has come (twin.c) */
static u8 rd_reg2(u16 a);
/* An instruction reaches a register in its last cycle. The picture unit has by then drawn the dots of the cycles before and one
 * more (Mesen2, NesCpu.cpp, StartCpuCycle: 5 or 7 of the 12 steps of a cycle, a dot is 4); the rest follows after the instruction. */
static u64 step_from; static int step_dots; static void ppu_run(int dots);
static void ppu_to_access(void) {
  if (flat) return;
  int want = (int)(N.cycles - step_from - 1) * 3 + 1;
  if (want > step_dots) { ppu_run(want - step_dots); step_dots = want; }
}
static u8 rd_reg(u16 a) { if (a < 0x4000) ppu_to_access(); u8 v = rd_reg2(a); if (nes_reg_fn) nes_reg_fn(a, v, 0, cur_off); return v; }
static u8 rd_reg2(u16 a) {
  if (a < 0x4000) switch (a & 7) {
    case 2: { if (flat) N.status ^= 0x80;     /* no time passes in flat mode: let the loops that wait for the blank end */
      u8 v = (N.status & 0xE0) | (N.open_bus & 0x1F); N.status &= 0x7F; N.toggle = 0; return N.open_bus = v; }
    case 4: return N.oam[N.oam_addr];
    case 7: { nes_touch++; u8 v = N.read_buffer; u16 ad = N.v & 0x3FFF;
      if (ad >= 0x3F00) { v = ppu_read(ad); N.read_buffer = N.nt[nt_index(ad)]; } else N.read_buffer = ppu_read(ad);
      N.v += N.ctrl & 4 ? 32 : 1; return N.open_bus = v; }
    default: return N.open_bus;
  }
  if (a == 0x4016 || a == 0x4017) {
    int p = a & 1; u8 v;
    if (N.strobe) N.pad_shift[p] = N.pad[p];
    v = N.pad_shift[p] & 1; N.pad_shift[p] = N.pad_shift[p] >> 1 | 0x80;
    return 0x40 | v;
  }
  if (a == 0x4015) return 0;
  return a >> 8;
}
static u8 rd(u16 a) {
  if (a < 0x2000) return N.ram[a & 0x7FF];
  if (a >= 0x8000) { u32 o = prg_off(a); cov[o] |= COV_READ; return prg[o]; }
  if (a >= 0x6000) return N.wram[a & 0x1FFF];
  return rd_reg(a);
}
u8 nes_peek(u16 a) { return a < 0x2000 ? N.ram[a & 0x7FF] : a >= 0x8000 ? prg[prg_off(a)] : a >= 0x6000 ? N.wram[a & 0x1FFF] : 0; }
static void bg_until(int);
static void wr(u16 a, u8 v) {
  if (a >= 0x2000 && (a < 0x4000 || a >= 0x8000)) ppu_to_access();
  if (render && a >= 0x2000 && (a < 0x4000 || a >= 0x8000) && !flat && N.line < 240 && N.dot < 256 && N.mask & 8) bg_until(N.dot);
  if (a < 0x2000) { a &= 0x7FF; if (wwatch[a] && wwatch_fn) wwatch_fn(a, v, cur_off); if (trace_write) trace_write[a] = 1; N.ram[a] = v; return; }
  if (nes_reg_fn && !flat) nes_reg_fn(a, v, 1, cur_off);
  if (a < 0x4000) {
    N.open_bus = v;
    switch (a & 7) {
      case 0: if (!flat && !(N.ctrl & 0x80) && (v & 0x80) && (N.status & 0x80)) N.nmi_pending = 1;
        N.ctrl = v; N.t = (N.t & ~0x0C00) | (v & 3) << 10; break;
      case 1: N.mask = v; break;
      case 3: N.oam_addr = v; break;
      case 4: N.oam[N.oam_addr++] = v; break;
      case 5: if (!N.toggle) { N.t = (N.t & ~0x1F) | v >> 3; N.fine_x = v & 7; }
        else N.t = (N.t & ~0x73E0) | (v & 7) << 12 | (v & 0xF8) << 2; N.toggle ^= 1; break;
      case 6: if (!N.toggle) N.t = (N.t & 0xFF) | (v & 0x3F) << 8; else { N.t = (N.t & 0xFF00) | v; N.v = N.t; } N.toggle ^= 1; break;
      case 7: nes_touch++; ppu_write(N.v, v); N.v += N.ctrl & 4 ? 32 : 1; break;
    }
    return;
  }
  if (a < 0x4018) {
    nes_touch++;
    if (a == 0x4014) { for (int i = 0; i < 256; i++) N.oam[(N.oam_addr + i) & 255] = rd(v << 8 | i); N.cycles += 513; return; }
    if (a == 0x4016) { nes_pad_taken = N.pad[0]; N.strobe = v & 1; if (v & 1) { N.pad_shift[0] = N.pad[0]; N.pad_shift[1] = N.pad[1]; } return; }
    N.apu[a & 0x1F] = v;
    if (apu_n < MAXLOG) { apu_log[apu_n].addr = a; apu_log[apu_n].val = v; apu_log[apu_n++].pc = cur_off; }
    return;
  }
  if (a >= 0x8000) switch (a & 0xE001) {
    case 0x8000: N.bank_select = v; break;
    case 0x8001: N.reg[N.bank_select & 7] = v; break;
    case 0xA000: N.mirroring = v & 1; break;
    case 0xA001: N.ram_protect = v; break;
    case 0xC000: N.irq_latch = v; break;
    case 0xC001: N.irq_counter = 0; N.irq_reload = 1; irq_due = N.cycles + 12000; break;
    case 0xE000: N.irq_enabled = 0; N.irq_line = 0; break;
    case 0xE001: N.irq_enabled = 1; break;
  } else if (a >= 0x6000) N.wram[a & 0x1FFF] = v;
}

/* ---- picture ------------------------------------------------------------------------------- */
static void inc_y(void) {
  if ((N.v & 0x7000) != 0x7000) { N.v += 0x1000; return; }
  N.v &= ~0x7000; int y = N.v >> 5 & 31;
  if (y == 29) { y = 0; N.v ^= 0x800; } else if (y == 31) y = 0; else y++;
  N.v = (N.v & ~0x3E0) | y << 5;
}
/* the tiles of a line, fetched as far as the picture has come: a change of tile banks in the middle of a line shows from there on */
static u8 ahead[33 * 8]; static int fetched;
static void bg_until(int dot) {
  int r;
  for (; fetched < 33 && (fetched < 2 || (fetched - 1) * 8 <= dot); fetched++) {
    int c = fetched; u16 v = N.v; int fy = v >> 12 & 7, x = (v & 31) + c;
    if (x > 31) v ^= 0x400;
    v = (v & ~31) | (x & 31);
    u8 t = N.nt[nt_index(0x2000 | (v & 0xFFF))], at = N.nt[nt_index(0x23C0 | (v & 0xC00) | (v >> 4 & 0x38) | (v >> 2 & 7))];
    at = at >> ((v >> 4 & 4) | (v & 2)) & 3;
    u16 pa = (N.ctrl & 0x10) << 8 | t << 4 | fy; u8 lo = *chr_ptr(pa, &r), hi = *chr_ptr(pa + 8, &r);
    for (int i = 0; i < 8; i++) { u8 px = (lo >> (7 - i) & 1) | (hi >> (7 - i) & 1) << 1; ahead[c * 8 + i] = px ? at << 2 | px : 0; }
  }
}
static void draw_line(int y) {
  u8 bg[256 + 16], line[256]; memset(bg, 0, sizeof bg);
  int r;
  if (N.mask & 8) {
    bg_until(999);
    for (int c = 0; c < 33; c++) for (int i = 0; i < 8; i++) { int x = c * 8 + i - N.fine_x; if (x >= 0 && x < 256) bg[x] = ahead[c * 8 + i]; }
    if (!(N.mask & 2)) memset(bg, 0, 8);
  }
  for (int x = 0; x < 256; x++) line[x] = bg[x];
  if (N.mask & 0x10) {
    int h = N.ctrl & 0x20 ? 16 : 8, n = 0; u8 done[256] = {0};
    for (int s = 0; s < 64 && n < 8; s++) {
      u8 *o = &N.oam[s * 4]; int d = y - 1 - o[0];
      if (d < 0 || d >= h) continue;
      n++;
      if (o[2] & 0x80) d = h - 1 - d;
      u16 pa = h == 16 ? ((o[1] & 1) << 12 | (o[1] & 0xFE) << 4 | (d & 8) << 1 | (d & 7)) : ((N.ctrl & 8) << 9 | o[1] << 4 | d);
      u8 lo = *chr_ptr(pa, &r), hi = *chr_ptr(pa + 8, &r);
      for (int i = 0; i < 8; i++) {
        int x = o[3] + i; if (x > 255) break;
        int b = o[2] & 0x40 ? i : 7 - i; u8 px = (lo >> b & 1) | (hi >> b & 1) << 1;
        if (!px || (x < 8 && !(N.mask & 4))) continue;
        if (s == 0 && bg[x] && x != 255) N.status |= 0x40;
        if (done[x]) continue;
        done[x] = 1;
        if (!(o[2] & 0x20) || !bg[x]) line[x] = 0x10 | (o[2] & 3) << 2 | px;
      }
    }
  }
  if (render) for (int x = 0; x < 256; x++) { u8 c = N.palette[line[x] & 3 ? line[x] : 0]; nes_screen[y * 256 + x] = N.mask & 1 ? c & 0x30 : c; }
}
static void clock_irq(void) {
  if (N.irq_counter == 0 || N.irq_reload) { N.irq_counter = N.irq_latch; N.irq_reload = 0; } else N.irq_counter--;
  if (N.irq_counter == 0 && N.irq_enabled) N.irq_line = 1;
}
static void ppu_run(int dots) {
  while (dots > 0) {
    int next = N.dot < 1 ? 1 : N.dot < 256 ? 256 : N.dot < 260 ? 260 : N.dot < 304 ? 304 : 341;
    int step = next - N.dot; if (step > dots) step = dots;
    N.dot += step; dots -= step;
    if (N.dot != next) continue;
    int vis = N.line < 240;
    switch (next) {
      case 1: if (N.line == 241) { N.status |= 0x80; if (N.ctrl & 0x80) N.nmi_pending = 1; }
              if (N.line == 261) N.status &= 0x1F; break;
      case 256: if (vis) { if (rendering()) { draw_line(N.line); inc_y(); } else if (render) memset(nes_screen + N.line * 256, N.palette[0], 256); } break;
      case 260: if ((vis || N.line == 261) && rendering()) { N.v = (N.v & ~0x041F) | (N.t & 0x041F); clock_irq(); } break;
      case 304: if (N.line == 261 && rendering()) N.v = N.t; break;
      case 341: N.dot = 0; fetched = 0; if (++N.line == 262) { N.line = 0; if ((N.frame & 1) && rendering()) N.dot = 1; } if (N.line == 240) N.frame++; break;
    }
  }
}

/* ---- cpu ----------------------------------------------------------------------------------- */
#define SETNZ(v) (N.p = (N.p & 0x7D) | ((v) & 0x80) | ((v) ? 0 : 2))
static void push(u8 v) { N.ram[0x100 | N.sp--] = v; }
static u8 pop(void) { return N.ram[0x100 | ++N.sp]; }
static void interrupt(u16 vec) {
  push(N.pc >> 8); push(N.pc); push((N.p & 0xEF) | 0x20); N.p |= 4;
  N.pc = prg[prg_off(vec)] | prg[prg_off(vec + 1)] << 8; cov[prg_off(N.pc)] |= COV_SUB; N.cycles += 7;
}
static const u8 cyc[256] = {
7,6,2,8,3,3,5,5,3,2,2,2,4,4,6,6,2,5,2,8,4,4,6,6,2,4,2,7,4,4,7,7,6,6,2,8,3,3,5,5,4,2,2,2,4,4,6,6,2,5,2,8,4,4,6,6,2,4,2,7,4,4,7,7,
6,6,2,8,3,3,5,5,3,2,2,2,3,4,6,6,2,5,2,8,4,4,6,6,2,4,2,7,4,4,7,7,6,6,2,8,3,3,5,5,4,2,2,2,5,4,6,6,2,5,2,8,4,4,6,6,2,4,2,7,4,4,7,7,
2,6,2,6,3,3,3,3,2,2,2,2,4,4,4,4,2,6,2,6,4,4,4,4,2,5,2,5,5,5,5,5,2,6,2,6,3,3,3,3,2,2,2,2,4,4,4,4,2,5,2,5,4,4,4,4,2,4,2,4,4,4,4,4,
2,6,2,8,3,3,5,5,2,2,2,2,4,4,6,6,2,5,2,8,4,4,6,6,2,4,2,7,4,4,7,7,2,6,2,8,3,3,5,5,2,2,2,2,4,4,6,6,2,5,2,8,4,4,6,6,2,4,2,7,4,4,7,7};
static u8 fetch(void) {
  u16 a = N.pc++;
  if (a >= 0x8000) { u32 o = prg_off(a); cov[o] |= COV_EXEC; cov_slot[o] |= 1 << (a >> 13 & 3); return prg[o]; }
  ram_exec = 1; return nes_peek(a);
}
static void adc(u8 v) { int r = N.a + v + (N.p & 1); N.p = (N.p & ~0x41) | (r >> 8 & 1) | ((~(N.a ^ v) & (N.a ^ r) & 0x80) >> 1); N.a = r; SETNZ(N.a); }
static void cmp(u8 a, u8 v) { int r = a - v; N.p = (N.p & ~1) | (a >= v); SETNZ((u8)r); }
static u8 asl(u8 v) { N.p = (N.p & ~1) | v >> 7; v <<= 1; SETNZ(v); return v; }
static u8 lsr(u8 v) { N.p = (N.p & ~1) | (v & 1); v >>= 1; SETNZ(v); return v; }
static u8 rol(u8 v) { u8 c = N.p & 1; N.p = (N.p & ~1) | v >> 7; v = v << 1 | c; SETNZ(v); return v; }
static u8 ror(u8 v) { u8 c = N.p & 1; N.p = (N.p & ~1) | (v & 1); v = v >> 1 | c << 7; SETNZ(v); return v; }
static void mark(u16 a, int f) { if (a >= 0x8000) cov[prg_off(a)] |= f; }

static void link_to(u16 a) {
  if (cur_off >> 31 || a < 0x8000) return;
  u32 t = prg_off(a) + 1, *e = edge[cur_off];
  for (int i = 0; i < EDGES; i++) { if (e[i] == t) return; if (!e[i]) { e[i] = t; return; } }
}
/* one instruction; returns cycles */
int nes_step(void) {
  u64 c0 = N.cycles; step_from = c0; step_dots = 0;
  if (flat && flat_irq && irq_due && N.cycles > irq_due && N.irq_enabled && N.ram[0x19] == 0xE2) { irq_due = 0; N.irq_line = 1; }
  if (N.nmi_pending) { N.nmi_pending = 0; interrupt(0xFFFA); }
  else if (N.irq_line && !(N.p & 4)) interrupt(0xFFFE);
  cur_off = N.pc >= 0x8000 ? prg_off(N.pc) : 0x80000000u | N.pc;
  if (!(cur_off >> 31) && hook[cur_off] && hook_fn && hook_fn(cur_off)) cur_off = N.pc >= 0x8000 ? prg_off(N.pc) : 0x80000000u | N.pc;
  if (trace_exec && !(cur_off >> 31)) { if (!trace_exec[cur_off]) { trace_exec[cur_off] = 1; trace_list[trace_n++] = cur_off; } }
  u8 op = fetch(); N.cycles += cyc[op];
  u16 ea = 0; u8 v; int lo = op & 0x1F, imm = 0;
#define PX(b, i) do { ea = (b) + (i); if (((b) ^ ea) & 0xFF00 && cyc[op] < 5 + (lo == 0x11)) N.cycles++; } while (0)
  switch (op) {                                     /* everything with an odd layout first */
    case 0x20: { u16 l = fetch(); u16 r = N.pc; push(r >> 8); push(r); N.pc = l | fetch() << 8; mark(N.pc, COV_SUB); link_to(N.pc); goto done; }
    case 0x4C: { u16 l = fetch(); N.pc = l | fetch() << 8; mark(N.pc, COV_JUMP); link_to(N.pc); goto done; }
    case 0x6C: { u16 l = fetch(); l |= fetch() << 8; N.pc = rd(l) | rd((l & 0xFF00) | ((l + 1) & 0xFF)) << 8; mark(N.pc, COV_JUMP); link_to(N.pc); goto done; }
    case 0x60: { u16 l = pop(); N.pc = (l | pop() << 8) + 1; goto done; }
    case 0x40: { N.p = pop() | 0x20; u16 l = pop(); N.pc = l | pop() << 8; goto done; }
    case 0x00: N.pc++; push(N.pc >> 8); push(N.pc); push(N.p | 0x30); N.p |= 4; N.pc = rd(0xFFFE) | rd(0xFFFF) << 8; goto done;
    case 0x08: push(N.p | 0x30); goto done; case 0x28: N.p = (pop() & 0xEF) | 0x20; goto done;
    case 0x48: push(N.a); goto done; case 0x68: N.a = pop(); SETNZ(N.a); goto done;
    case 0x18: N.p &= ~1; goto done; case 0x38: N.p |= 1; goto done; case 0x58: N.p &= ~4; goto done; case 0x78: N.p |= 4; goto done;
    case 0xB8: N.p &= ~0x40; goto done; case 0xD8: N.p &= ~8; goto done; case 0xF8: N.p |= 8; goto done;
    case 0x88: N.y--; SETNZ(N.y); goto done; case 0xC8: N.y++; SETNZ(N.y); goto done; case 0xCA: N.x--; SETNZ(N.x); goto done; case 0xE8: N.x++; SETNZ(N.x); goto done;
    case 0x8A: N.a = N.x; SETNZ(N.a); goto done; case 0x98: N.a = N.y; SETNZ(N.a); goto done; case 0xA8: N.y = N.a; SETNZ(N.y); goto done; case 0xAA: N.x = N.a; SETNZ(N.x); goto done;
    case 0xBA: N.x = N.sp; SETNZ(N.x); goto done; case 0x9A: N.sp = N.x; goto done; case 0xEA: goto done;
    case 0x0A: N.a = asl(N.a); goto done; case 0x4A: N.a = lsr(N.a); goto done; case 0x2A: N.a = rol(N.a); goto done; case 0x6A: N.a = ror(N.a); goto done;
  }
  if (lo == 0x10) {                                 /* branches */
    static const u8 fl[4] = {0x80, 0x40, 1, 2}; s8 d = fetch();
    if (!!(N.p & fl[op >> 6]) == (op >> 5 & 1)) { u16 t = N.pc + d; N.cycles += 1 + (((t ^ N.pc) & 0xFF00) != 0); N.pc = t; mark(t, COV_JUMP); }
    goto done;
  }
  { int stx = (op & 0xC3) == 0x82 || (op & 0xC3) == 0x83;     /* stx/ldx/lax/sax index with Y */
  switch (lo) {
    case 0x00: case 0x02: case 0x09: case 0x0B: imm = 1; break;
    case 0x01: case 0x03: { u8 z = fetch() + N.x; ea = N.ram[z] | N.ram[(u8)(z + 1)] << 8; break; }
    case 0x04: case 0x05: case 0x06: case 0x07: ea = fetch(); break;
    case 0x0C: case 0x0D: case 0x0E: case 0x0F: ea = fetch(); ea |= fetch() << 8; break;
    case 0x11: case 0x13: { u8 z = fetch(); u16 b = N.ram[z] | N.ram[(u8)(z + 1)] << 8; PX(b, N.y); break; }
    case 0x14: case 0x15: ea = (u8)(fetch() + N.x); break;
    case 0x16: case 0x17: ea = (u8)(fetch() + (stx || (op & 0xC0) == 0x80 ? N.y : N.x)); break;
    case 0x19: case 0x1B: { u16 b = fetch(); b |= fetch() << 8; PX(b, N.y); break; }
    case 0x1C: case 0x1D: { u16 b = fetch(); b |= fetch() << 8; PX(b, N.x); break; }
    case 0x1E: case 0x1F: { u16 b = fetch(); b |= fetch() << 8; PX(b, (op & 0xC0) == 0x80 ? N.y : N.x); break; }
    default: N.jammed = 1; goto done;
  } }
#define RD (imm ? fetch() : rd(ea))
  if ((op & 3) == 1) switch (op >> 5) {
    case 0: N.a |= RD; SETNZ(N.a); break; case 1: N.a &= RD; SETNZ(N.a); break; case 2: N.a ^= RD; SETNZ(N.a); break; case 3: adc(RD); break;
    case 4: if (imm) fetch(); else wr(ea, N.a); break; case 5: N.a = RD; SETNZ(N.a); break; case 6: cmp(N.a, RD); break; case 7: adc(RD ^ 0xFF); break;
  } else if ((op & 3) == 2) switch (op >> 5) {
    case 0: v = rd(ea); wr(ea, asl(v)); break; case 1: v = rd(ea); wr(ea, rol(v)); break; case 2: v = rd(ea); wr(ea, lsr(v)); break; case 3: v = rd(ea); wr(ea, ror(v)); break;
    case 4: wr(ea, N.x); break; case 5: N.x = RD; SETNZ(N.x); break;
    case 6: v = rd(ea) - 1; wr(ea, v); SETNZ(v); break; case 7: v = rd(ea) + 1; wr(ea, v); SETNZ(v); break;
  } else if ((op & 3) == 0) switch (op) {
    case 0x24: case 0x2C: v = rd(ea); N.p = (N.p & 0x3D) | (v & 0xC0) | (v & N.a ? 0 : 2); break;
    case 0x84: case 0x8C: case 0x94: wr(ea, N.y); break;
    case 0xA0: case 0xA4: case 0xAC: case 0xB4: case 0xBC: N.y = RD; SETNZ(N.y); break;
    case 0xC0: case 0xC4: case 0xCC: cmp(N.y, RD); break; case 0xE0: case 0xE4: case 0xEC: cmp(N.x, RD); break;
    default: N.jammed = 1;
  } else N.jammed = 1;                              /* unofficial opcodes: stop and say so */
done:;
  int used = N.cycles - c0;
  if (!flat) ppu_run(used * 3 - step_dots);
  step_dots = 1 << 30;                             /* outside an instruction: nes_rd, nes_wr */
  return used;
}
void nes_power(void) {
  memset(&N, 0, sizeof N); N.p = 0x24; N.sp = 0xFD; N.reg[6] = 0; N.reg[7] = 1; N.reg[2] = 4; N.reg[3] = 5; N.reg[4] = 6; N.reg[5] = 7; N.reg[1] = 2;
  N.pc = prg[prg_off(0xFFFC)] | prg[prg_off(0xFFFD)] << 8; N.cycles = 7;
}
/* run to line 240 of the next frame; 0 = fine */
int nes_frame(void) { u64 f = N.frame; int g = 0; while (N.frame == f) { nes_step(); if (N.jammed) return 1; if (++g > 200000) return 2; } return 0; }
u16 finish_at[4];              /* those that are set: a call also ends when it gets to one of these addresses */
static int finished(void) { for (int i = 0; i < 4; i++) if (finish_at[i] && N.pc == finish_at[i]) return 1; return 0; }
/* call a routine: registers and memory are in N; returns 0 when it returned to us, 1 jammed, 2 too long */
int nes_call(u16 addr, int limit) {
  u8 sp = N.sp; push(0x3F); push(0xFE); N.pc = addr; int was = flat; flat = 1; int r = 2;
  while (limit-- > 0) { if ((N.pc == 0x3FFF && N.sp == sp) || finished()) { r = 0; break; } nes_step(); if (N.jammed) { r = 1; break; } }
  flat = was; return r;
}
int by_rti;                     /* what has been entered is an interrupt: only an RTI returns from it; 2: nothing does, it sets the stack back */
/* run the routine that has just been entered (return address on the stack) to its end */
int nes_finish(int limit) {
  u8 sp = N.sp + 2, in = N.sp + 3; int was = flat; flat = 1; int r = 2;
  while (limit-- > 0) { u8 op = nes_peek(N.pc); nes_step(); if (N.jammed) { r = 1; break; } if ((by_rti ? by_rti == 1 && op == 0x40 && N.sp == in : op == 0x60 && N.sp == sp) || finished()) { r = 0; break; } }
  flat = was; return r;
}
void nes_time(int cycles) { N.cycles += cycles; ppu_run(cycles * 3); }
int nes_size(void) { return sizeof N; }
int nes_load(const char *f) { FILE *h = fopen(f, "rb"); if (!h) return 1; fseek(h, 16, 0); int k = fread(prg, 1, PRG_SIZE, h) == PRG_SIZE && fread(chr_rom, 1, CHR_SIZE, h) == CHR_SIZE; fclose(h); return !k; }
u8 nes_rd(u16 a) { int was = flat; flat = 1; u8 v = rd(a); flat = was; return v; } void nes_wr(u16 a, u8 v) { int was = flat; flat = 1; wr(a, v); flat = was; }
const u8 *nes_prg(void) { return prg; }
