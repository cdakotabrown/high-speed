/* Picture unit, mapper and time. The C of the game calls hw_read, hw_write and hw_spend; each of them lets a few processor cycles
 * pass, three dots of the picture for each. When the picture reaches the blank or a line that the mapper counts, the game's
 * interrupt routine is called from there, as the hardware would do it. Calculations cost no time here: that is the difference
 * to the console, see docs/pc.md. */
#include <setjmp.h>
#include <string.h>
#include <ucontext.h>
#include "console.h"
#include "../c/game.h"
Console con; u8 con_screen[SCREEN_H * SCREEN_W]; long con_late; int con_frame_line = SCREEN_H;
static const u8 *chr_rom;
u8 ram[0x800]; const u8 *prg;
void Nmi(void); void Irq(void);

/* ---- cartridge ---- */
static int chr_bank(u16 a) {
  int s = (a >> 10) ^ (con.select >> 7 ? 4 : 0);
  return s < 2 ? (con.reg[0] & 0xFE) | s : s < 4 ? (con.reg[1] & 0xFE) | (s & 1) : con.reg[s - 2];
}
static const u8 *chr(u16 a) { int b = chr_bank(a); return b & 0x40 ? &con.chr_ram[(b & 7) << 10 | (a & 0x3FF)] : &chr_rom[(b & 63) << 10 | (a & 0x3FF)]; }
static int nt_at(u16 a) { return con.mirroring & 1 ? (a & 0x800) >> 1 | (a & 0x3FF) : a & 0x7FF; }
static int colour_at(u16 a) { a &= 31; return (a & 0x13) == 0x10 ? a & 15 : a; }
static void count_line(void) {
  if (!con.counter || con.reload) { con.counter = con.latch; con.reload = 0; } else con.counter--;
  if (!con.counter && con.irq_on) con.irq_line = 1;
}

/* ---- picture ---- */
static u8 vram_read(u16 a) { a &= 0x3FFF; return a < 0x2000 ? *chr(a) : a < 0x3F00 ? con.nt[nt_at(a)] : con.palette[colour_at(a)]; }
static void vram_write(u16 a, u8 v) {
  a &= 0x3FFF;
  if (a >= 0x3F00) con.palette[colour_at(a)] = v & 63;
  else if (a >= 0x2000) con.nt[nt_at(a)] = v;
  else { int b = chr_bank(a); if (b & 0x40) con.chr_ram[(b & 7) << 10 | (a & 0x3FF)] = v; }
}
static bool drawing(void) { return con.mask & 0x18; }
static u8 tiles[33 * 8]; static int fetched;                  /* of the line that is being drawn */
/* Fetches the line's tiles as far as the picture has come. Called before each change of a register, so that new tile banks show
 * from the right place in the line on. */
static void fetch_until(int dot) {
  for (; fetched < 33 && (fetched < 2 || (fetched - 1) * 8 <= dot); fetched++) {
    int column = (con.v & 31) + fetched; u16 v = (u16)((con.v & ~31) | (column & 31)); if (column > 31) v ^= 0x400;
    u8 tile = con.nt[nt_at(v & 0xFFF)], at = con.nt[nt_at(0x3C0 | (v & 0xC00) | (v >> 4 & 0x38) | (v >> 2 & 7))];
    at = at >> ((v >> 4 & 4) | (v & 2)) & 3;
    u16 a = (u16)((con.ctrl & 0x10) << 8 | tile << 4 | (v >> 12 & 7)); u8 lo = *chr(a), hi = *chr(a + 8);
    for (int i = 0; i < 8; i++) { u8 p = (lo >> (7 - i) & 1) | (hi >> (7 - i) & 1) << 1; tiles[fetched * 8 + i] = p ? at << 2 | p : 0; }
  }
}
static void before_change(void) { if (con.line < SCREEN_H && con.dot < 256 && con.mask & 8) fetch_until(con.dot); }
static void background(u8 *bg) { fetch_until(999); memcpy(bg, tiles + con.fine_x, 256); if (!(con.mask & 2)) memset(bg, 0, 8); }
static void sprites(int y, const u8 *bg, u8 *line) {
  int h = con.ctrl & 0x20 ? 16 : 8, n = 0; bool done[256] = { false };
  for (int s = 0; s < 64 && n < 8; s++) {
    const u8 *o = &con.oam[s * 4]; int d = y - 1 - o[0];
    if (d < 0 || d >= h) continue;
    n++;
    if (o[2] & 0x80) d = h - 1 - d;
    u16 a = (u16)(h == 16 ? (o[1] & 1) << 12 | (o[1] & 0xFE) << 4 | (d & 8) << 1 | (d & 7) : (con.ctrl & 8) << 9 | o[1] << 4 | d);
    u8 lo = *chr(a), hi = *chr(a + 8);
    for (int i = 0; i < 8 && o[3] + i < 256; i++) {
      int x = o[3] + i, b = o[2] & 0x40 ? i : 7 - i; u8 p = (lo >> b & 1) | (hi >> b & 1) << 1;
      if (!p || (x < 8 && !(con.mask & 4))) continue;
      if (!s && bg[x] && x != 255) con.status |= 0x40;
      if (done[x]) continue;
      done[x] = true;
      if (!(o[2] & 0x20) || !bg[x]) line[x] = 0x10 | (o[2] & 3) << 2 | p;
    }
  }
}
static void draw_line(int y) {
  u8 bg[256] = { 0 }, line[256], *to = con_screen + y * 256;
  if (con.mask & 8) background(bg);
  memcpy(line, bg, 256);
  if (con.mask & 0x10) sprites(y, bg, line);
  for (int x = 0; x < 256; x++) { u8 c = con.palette[line[x] & 3 ? line[x] : 0]; to[x] = con.mask & 1 ? c & 0x30 : c; }
  if ((con.v & 0x7000) != 0x7000) { con.v += 0x1000; return; }                        /* one line down */
  con.v &= ~0x7000; int row = con.v >> 5 & 31;
  if (row == 29) { row = 0; con.v ^= 0x800; } else row = (row + 1) & 31;
  con.v = (u16)((con.v & ~0x3E0) | row << 5);
}
static void run_picture(int dots) {
  while (dots > 0) {
    int next = con.dot < 1 ? 1 : con.dot < 256 ? 256 : con.dot < 260 ? 260 : con.dot < 304 ? 304 : 341, step = next - con.dot;
    if (step > dots) step = dots;
    con.dot += step; dots -= step;
    if (con.dot != next) continue;
    bool seen = con.line < SCREEN_H, before = con.line == 261;
    switch (next) {
      case 1: if (con.line == 241) { con.status |= 0x80; if (con.ctrl & 0x80) con.nmi_pending = true; }
              if (before) con.status &= 0x1F;
              break;
      case 256: if (seen) { if (drawing()) draw_line(con.line); else memset(con_screen + con.line * 256, con.palette[0], 256); } break;
      case 260: if ((seen || before) && drawing()) { con.v = (con.v & ~0x041F) | (con.t & 0x041F); count_line(); } break;
      case 304: if (before && drawing()) con.v = con.t; break;
      case 341: con.dot = 0; fetched = 0;
                if (++con.line == 262) { con.line = 0; if ((con.frame & 1) && drawing()) con.dot = 1; }
                if (con.line == con_frame_line) con.frame++;
                break;
    }
  }
}

/* ---- time and interrupts ----
 * The game runs in a coroutine, so that loading and speech can go on over many pictures. */
static ucontext_t host, game; static char stack[1 << 20]; static uint64_t stop_at; static jmp_buf next_frame;
static bool may_nest(void) { return GameState & 0x80 || GameState == 2 || GameState == 0x46; }
static uint64_t enter(void) { if (!con.depth++) con.handler_began = con.cycles; return con.cycles; }
static void leave(uint64_t since) { if (!--con.depth) con.handler_cycles += con.cycles - since; }
static void poll(void) {
  if (con.frame >= stop_at) swapcontext(&game, &host);        /* the picture is complete */
  if (con.nmi_pending && con.busy) {
    if (!may_nest()) { con_late++; con.depth = 0; longjmp(next_frame, 1); }   /* the rest of the frame is dropped, as in the original, which sets its stack back */
    con.nmi_pending = false; bool was = con.irq_masked; con.irq_masked = true; uint64_t t = enter(); hw_spend(7); Nmi(); con.irq_masked = was; leave(t);
  }
  if (con.irq_line && !con.irq_masked) { con.irq_masked = true; uint64_t t = enter(); hw_spend(7); Irq(); con.irq_masked = false; con.irqs++; leave(t); }
}
static int owed;                                             /* hw_spend(-3): the next ones spend that much less */
void hw_waiting(void) {}
void hw_spend(int cycles) {
  if (cycles < 0) { owed -= cycles; return; }
  if (owed) { int k = owed < cycles ? owed : cycles; owed -= k; cycles -= k; }
  while (cycles > 0) { int n = cycles > 6 ? 6 : cycles; cycles -= n; con.cycles += n; apu_run(n); run_picture(3 * n); poll(); }
}
/* An access takes four cycles, and the register is reached in the last: the picture unit has then drawn the dots of the three
 * before and one more, as in tools/emu/nes.c. */
static bool no_last; static void write_now(u16 a, u8 v); static u8 read_now(u16 a);
static void access_begins(void) { hw_spend(3); no_last = owed > 0; if (no_last) owed--; else run_picture(1); }
static void access_ends(void) { if (no_last) { no_last = false; return; } con.cycles++; apu_run(1); run_picture(2); poll(); }
void hw_irq_on(void) { con.irq_masked = false; hw_spend(2); }
void hw_idle(void) { for (uint64_t n = con.irqs; con.irqs == n; ) hw_spend(3); }
static void game_runs(void) {
  con.busy = true; Reset(); con.busy = false; con.work_ended = con.cycles; con.work_line = con.line;
  setjmp(next_frame);
  for (;;) {                                                   /* F:FA70: wait for the next picture */
    while (!con.nmi_pending) hw_spend(3);
    con.nmi_pending = false; con.busy = con.irq_masked = true; con.work_no++; con.work_began = con.cycles; hw_spend(7); Nmi(); con.busy = false; con.work_ended = con.cycles; con.work_line = con.line;   /* line interrupts come only if the frame has allowed them */
  }
}
void con_power(const u8 *prg_128k, const u8 *chr_64k) {
  memset(&con, 0, sizeof con); memset(ram, 0, sizeof ram); prg = prg_128k; chr_rom = chr_64k; con_late = 0; owed = 0;
  con.cycles = 7;                                              /* the processor's own start; the picture unit begins after it, as in tools/emu */
  static const u8 start[8] = { 0, 2, 4, 5, 6, 7, 0, 1 }; memcpy(con.reg, start, 8);
  con.irq_masked = true; apu_reset();
  getcontext(&game); game.uc_stack.ss_sp = stack; game.uc_stack.ss_size = sizeof stack; game.uc_link = 0; makecontext(&game, game_runs, 0);
}
void con_frame(void) { stop_at = con.frame + 1; swapcontext(&host, &game); }

/* ---- registers ---- */
void hw_write(u16 a, u8 v) {
  bool timed = a != 0x4011;         /* the times of speech in c/sound.c contain the writes */
  if (timed) access_begins();
  write_now(a, v);
  if (timed) access_ends();
}
static void write_now(u16 a, u8 v) {
  if (a < 0x4000 || a >= 0x8000) before_change();
  if (a < 0x4000) {
    con.open_bus = v;
    switch (a & 7) {
      case 0: if (!(con.ctrl & 0x80) && v & 0x80 && con.status & 0x80) con.nmi_pending = true;
              con.ctrl = v; con.t = (u16)((con.t & ~0x0C00) | (v & 3) << 10); break;
      case 1: con.mask = v; break;
      case 3: con.oam_addr = v; break;
      case 4: con.oam[con.oam_addr++] = v; break;
      case 5: if (!con.toggle) { con.t = (u16)((con.t & ~0x1F) | v >> 3); con.fine_x = v & 7; }
              else con.t = (u16)((con.t & ~0x73E0) | (v & 7) << 12 | (v & 0xF8) << 2);
              con.toggle ^= 1; break;
      case 6: if (!con.toggle) con.t = (u16)((con.t & 0xFF) | (v & 0x3F) << 8); else con.v = con.t = (u16)((con.t & 0xFF00) | v);
              con.toggle ^= 1; break;
      case 7: vram_write(con.v, v); con.v += con.ctrl & 4 ? 32 : 1; break;
    }
  } else if (a == 0x4014) { for (int i = 0; i < 256; i++) con.oam[(con.oam_addr + i) & 255] = ram[(v << 8 | i) & 0x7FF]; hw_spend(513); }
  else if (a == 0x4016) { con.strobe = v & 1; if (con.strobe) { con.shift[0] = con.pad[0]; con.shift[1] = con.pad[1]; } }
  else if (a < 0x4018) apu_write(a, v);
  else switch (a & 0xE001) {
    case 0x8000: con.select = v; break;
    case 0x8001: con.reg[con.select & 7] = v; break;
    case 0xA000: con.mirroring = v & 1; break;
    case 0xC000: con.latch = v; break;
    case 0xC001: con.counter = 0; con.reload = 1; break;
    case 0xE000: con.irq_on = con.irq_line = 0; break;
    case 0xE001: con.irq_on = 1; break;
  }
}
u8 hw_read(u16 a) { access_begins(); u8 v = read_now(a); access_ends(); return v; }
static u8 read_now(u16 a) {
  if (a == 0x2002) { u8 v = (con.status & 0xE0) | (con.open_bus & 0x1F); con.status &= 0x7F; con.toggle = 0; return con.open_bus = v; }
  if (a == 0x2007) {
    u16 at = con.v & 0x3FFF; u8 v = con.read_buffer;
    if (at >= 0x3F00) { v = vram_read(at); con.read_buffer = con.nt[nt_at(at)]; } else con.read_buffer = vram_read(at);
    con.v += con.ctrl & 4 ? 32 : 1; return con.open_bus = v;
  }
  if (a == 0x4016 || a == 0x4017) {
    int p = a & 1; if (con.strobe) con.shift[p] = con.pad[p];
    u8 v = con.shift[p] & 1; con.shift[p] = con.shift[p] >> 1 | 0x80; return 0x40 | v;
  }
  return con.open_bus;
}
/* the 64 colours as a television of the time shows them, about */
const uint32_t con_rgb[64] = {
  0x626262, 0x001FB2, 0x2404C8, 0x5200B2, 0x730076, 0x800024, 0x730B00, 0x522800, 0x244400, 0x005700, 0x005C00, 0x005324, 0x003C76, 0, 0, 0,
  0xABABAB, 0x0D57FF, 0x4B30FF, 0x8A13FF, 0xBC08D6, 0xD21269, 0xC72E00, 0x9D5400, 0x607B00, 0x209800, 0x00A300, 0x009942, 0x007DB4, 0, 0, 0,
  0xFFFFFF, 0x53AEFF, 0x9085FF, 0xD365FF, 0xFF57FF, 0xFF5DCF, 0xFF7757, 0xFA9E00, 0xBDC700, 0x7AE700, 0x43F611, 0x26EF7E, 0x2CD5F6, 0x4E4E4E, 0, 0,
  0xFFFFFF, 0xB6E1FF, 0xCED1FF, 0xE9C3FF, 0xFFBCFF, 0xFFBDF4, 0xFFC6C3, 0xFFD59A, 0xE9E681, 0xCEF481, 0xB6FB9A, 0xA9FAC3, 0xA9F0F4, 0xB8B8B8, 0, 0 };
