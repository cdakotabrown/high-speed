/* The console around the C of the game: picture unit, cartridge (mapper 119), sound unit, pads and time. No processor: the
 * game is C. See docs/pc.md. */
#ifndef CONSOLE_H
#define CONSOLE_H
#include <stdint.h>
#include <stdbool.h>
enum { SCREEN_W = 256, SCREEN_H = 240, CPU_HZ = 1789773, SOUND_HZ = 48000, SOUND_MAX = 4096 };
typedef struct {
  /* cartridge */
  uint8_t reg[8], select, mirroring, latch, counter, reload, irq_on, irq_line;
  /* picture unit */
  uint8_t ctrl, mask, status, oam_addr, toggle, fine_x, read_buffer, open_bus;
  uint16_t v, t;
  uint8_t nt[0x800], chr_ram[0x2000], palette[32], oam[256];
  int line, dot; uint64_t frame, cycles;
  /* pads: A B SELECT START UP DOWN LEFT RIGHT from bit 0 on */
  uint8_t pad[2], shift[2], strobe;
  /* what the processor would hold */
  bool nmi_pending, irq_masked, busy;
  uint64_t irqs;                                         /* line interrupts served */
  /* for the tests: interrupts that are being served inside a frame's logic, the time they took, frames of logic begun */
  int depth, work_line; uint64_t handler_cycles, handler_began, work_no, work_began, work_ended;   /* work_ended, work_line: when the last frame's logic was over */
} Console;
extern Console con;
extern uint8_t con_screen[SCREEN_H * SCREEN_W];          /* colour numbers 0-63 */
extern const uint32_t con_rgb[64];
extern int con_frame_line;                             /* con_frame() returns when this line begins: 240, the picture is complete. pc/free.c sets 241, the line of the blank interrupt */
extern long con_late;                                   /* frames whose rest was dropped, because the next picture came too soon; the original does that in the menus */
void con_power(const uint8_t *prg_128k, const uint8_t *chr_64k);
void con_frame(void);                                   /* from one line 240 to the next */
int con_sound(int16_t *to, int max);                    /* takes what has been made since the last call */
/* sound.c of this folder */
void apu_reset(void);
void apu_write(uint16_t reg, uint8_t v);
void apu_run(int cycles);
#endif
