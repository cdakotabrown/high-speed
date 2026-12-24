/* The sound unit: two pulses, triangle, noise and the 7-bit level that speech is written to. The game never lets the unit
 * fetch samples by itself (register $4015 gets $0F at most), so that part is missing.
 * From general knowledge of the 2A03 (NESdev wiki): lengths, envelopes, sweeps, periods, the mixer's formula. */
#include <math.h>
#include <string.h>
#include "console.h"
typedef uint8_t u8; typedef uint16_t u16;
static const u8 lengths[32] = { 10, 254, 20, 2, 40, 4, 80, 6, 160, 8, 60, 10, 14, 12, 26, 14, 12, 16, 24, 18, 48, 20, 96, 22, 192, 24, 72, 26, 16, 28, 32, 30 };
static const u16 noise_periods[16] = { 4, 8, 16, 32, 64, 96, 128, 160, 202, 254, 380, 508, 762, 1016, 2034, 4068 };
static const u8 duty[4] = { 0x40, 0x60, 0x78, 0x9F };          /* 8 steps, first one in bit 7 */
typedef struct { u8 r[4], length, decay, wait, step, sweep_wait; bool start, sweep_start; int timer, period; } Voice;
static struct { Voice v[4]; u8 on, level, linear; bool linear_start; u16 noise; bool five; int frame_at; bool odd;
  double sum; int count, phase; float low, high; int16_t out[SOUND_MAX]; int n; } a;
static float pulse_mix[31], other_mix[203];

void apu_reset(void) {
  memset(&a, 0, sizeof a); a.noise = 1;
  for (int i = 1; i < 31; i++) pulse_mix[i] = 95.52f / (8128.f / i + 100);
  for (int i = 1; i < 203; i++) other_mix[i] = 163.67f / (24329.f / i + 100);
}
static u8 loudness(const Voice *v) { return v->r[0] & 0x10 ? v->r[0] & 15 : v->decay; }
static void quarter(void) {
  for (int i = 0; i < 4; i++) {
    Voice *v = &a.v[i]; if (i == 2) continue;
    if (v->start) { v->start = false; v->decay = 15; v->wait = v->r[0] & 15; }
    else if (v->wait) v->wait--; else { v->wait = v->r[0] & 15; if (v->decay) v->decay--; else if (v->r[0] & 0x20) v->decay = 15; }
  }
  if (a.linear_start) a.linear = a.v[2].r[0] & 0x7F; else if (a.linear) a.linear--;
  if (!(a.v[2].r[0] & 0x80)) a.linear_start = false;
}
static int sweep_to(int i) {
  Voice *v = &a.v[i]; int by = v->period >> (v->r[1] & 7);
  return v->r[1] & 8 ? v->period - by - (i == 0) : v->period + by;
}
static bool silent(int i) { return a.v[i].period < 8 || sweep_to(i) > 0x7FF; }
static void half(void) {
  for (int i = 0; i < 4; i++) if (a.v[i].length && !(a.v[i].r[0] & (i == 2 ? 0x80 : 0x20))) a.v[i].length--;
  for (int i = 0; i < 2; i++) {
    Voice *v = &a.v[i];
    if (!v->sweep_wait && v->r[1] & 0x80 && v->r[1] & 7 && !silent(i)) { int p = sweep_to(i); v->period = p < 0 ? 0 : p; }
    if (!v->sweep_wait || v->sweep_start) { v->sweep_wait = v->r[1] >> 4 & 7; v->sweep_start = false; } else v->sweep_wait--;
  }
}
void apu_write(u16 reg, u8 x) {
  if (reg < 0x4010) {
    int i = reg >> 2 & 3; Voice *v = &a.v[i]; v->r[reg & 3] = x;
    if (i == 3) { if ((reg & 3) == 2) v->period = noise_periods[x & 15]; }
    else if ((reg & 3) == 2) v->period = (v->period & 0x700) | x;
    else if ((reg & 3) == 3) v->period = (v->period & 0xFF) | (x & 7) << 8;
    if ((reg & 3) == 1 && i < 2) v->sweep_start = true;
    if ((reg & 3) == 3) { if (a.on >> i & 1) v->length = lengths[x >> 3]; v->start = true; if (i < 2) v->step = 0; if (i == 2) a.linear_start = true; }
  } else if (reg == 0x4011) a.level = x & 0x7F;
  else if (reg == 0x4015) { a.on = x; for (int i = 0; i < 4; i++) if (!(x >> i & 1)) a.v[i].length = 0; }
  else if (reg == 0x4017) { a.five = x >> 7; a.frame_at = 0; if (a.five) { quarter(); half(); } }
}
static void sequencer(void) {
  switch (++a.frame_at) {
    case 7457: case 22371: quarter(); break;
    case 14913: quarter(); half(); break;
    case 29829: if (!a.five) { quarter(); half(); } break;
    case 29830: if (!a.five) a.frame_at = 0; break;
    case 37281: quarter(); half(); break;
    case 37282: a.frame_at = 0; break;
  }
}
void apu_run(int cycles) {
  while (cycles--) {
    sequencer(); a.odd = !a.odd;
    if (a.odd) for (int i = 0; i < 2; i++) { Voice *v = &a.v[i]; if (v->timer) v->timer--; else { v->timer = v->period; v->step = (v->step + 1) & 7; } }
    Voice *t = &a.v[2], *z = &a.v[3];
    if (t->timer) t->timer--; else { t->timer = t->period; if (t->length && a.linear && t->period > 1) t->step = (t->step + 1) & 31; }   /* faster than anyone hears: held */
    if (z->timer) z->timer--; else { z->timer = z->period - 1; int b = (a.noise ^ a.noise >> (z->r[2] & 0x80 ? 6 : 1)) & 1; a.noise = (u16)(a.noise >> 1 | b << 14); }
    int p = 0;
    for (int i = 0; i < 2; i++) { Voice *v = &a.v[i]; if (v->length && !silent(i) && duty[v->r[0] >> 6] << v->step & 0x80) p += loudness(v); }
    int tri = t->step < 16 ? 15 - t->step : t->step - 16, noi = z->length && !(a.noise & 1) ? loudness(z) : 0;
    a.sum += pulse_mix[p] + other_mix[3 * tri + 2 * noi + a.level]; a.count++;
    if ((a.phase += SOUND_HZ) < CPU_HZ) continue;
    a.phase -= CPU_HZ;
    float s = (float)(a.sum / a.count); a.sum = 0; a.count = 0;
    a.low += (s - a.low) * 0.8f;                               /* the console's own filters, about: 14 kHz down, 40 Hz up */
    a.high += (a.low - a.high) * 0.005f;
    float o = (a.low - a.high) * 30000; if (o > 32767) o = 32767; if (o < -32768) o = -32768;
    if (a.n < SOUND_MAX) a.out[a.n++] = (int16_t)o;
  }
}
int con_sound(int16_t *to, int max) { int n = a.n < max ? a.n : max; memcpy(to, a.out, n * 2); a.n = 0; return n; }
