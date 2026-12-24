/* A small NES (2A03, mapper 119, enough of the 2C02) for coverage, captures and comparing C with ROM code.
 * Timing is per instruction and per scanline: good enough to run the game, NOT a reference. Mesen2 is the reference. */
#ifndef NES_H
#define NES_H
#include <stdint.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64; typedef int8_t s8;
#define PRG_SIZE 0x20000
#define CHR_SIZE 0x10000
typedef struct {
  /* cpu */
  u8 a, x, y, sp, p; u16 pc;
  u8 nmi_pending, irq_line, jammed;
  u64 cycles;
  u8 ram[0x800], wram[0x2000];
  /* mapper 119 */
  u8 reg[8], bank_select, mirroring, ram_protect;
  u8 irq_latch, irq_counter, irq_reload, irq_enabled;
  /* ppu */
  u8 ctrl, mask, status, oam_addr, toggle, fine_x, read_buffer, open_bus;
  u16 v, t;
  u8 nt[0x800], chr_ram[0x2000], palette[32], oam[256];
  int line, dot; u64 frame;
  /* pads */
  u8 pad[2], pad_shift[2], strobe;
  /* apu registers as written */
  u8 apu[0x18];
} Nes;
/* a write to the sound unit */
typedef struct { u16 addr; u8 val; u32 pc; } Write;
/* coverage flags */
enum { COV_EXEC = 1, COV_READ = 2, COV_JUMP = 4, COV_SUB = 8 };
#endif
