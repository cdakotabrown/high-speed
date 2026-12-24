/* High Speed as a PC program. The player brings the ROM: pictures, tables, music and speech are read from it, no code of it runs.
 *   high-speed [rom.nes]
 *   high-speed [rom.nes] --frames N [--press 1500:8,1505:0] [--wav out.wav] [--picture N:out.ppm]     without a window, for tests
 * Buttons as numbers: A 1, B 2, SELECT 4, START 8, UP 16, DOWN 32, LEFT 64, RIGHT 128. */
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "console.h"
enum { PRG = 0x20000, CHR = 0x10000 };
static uint8_t rom[PRG + CHR];

/* ---- SHA-1, to know the cartridge ---- */
static uint32_t rol(uint32_t v, int n) { return v << n | v >> (32 - n); }
static void block(uint32_t *h, const uint8_t *p) {
  uint32_t w[80], a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
  for (int i = 0; i < 16; i++) w[i] = (uint32_t)p[i * 4] << 24 | p[i * 4 + 1] << 16 | p[i * 4 + 2] << 8 | p[i * 4 + 3];
  for (int i = 16; i < 80; i++) w[i] = rol(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
  for (int i = 0; i < 80; i++) {
    uint32_t f = i < 20 ? ((b & c) | (~b & d)) + 0x5A827999 : i < 40 ? (b ^ c ^ d) + 0x6ED9EBA1 : i < 60 ? ((b & c) | (b & d) | (c & d)) + 0x8F1BBCDC : (b ^ c ^ d) + 0xCA62C1D6;
    uint32_t t = rol(a, 5) + f + e + w[i]; e = d; d = c; c = rol(b, 30); b = a; a = t;
  }
  h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e;
}
static bool right_rom(void) {
  static const uint32_t want[5] = { 0x63b1b7ad, 0xdd85f6df, 0x6ac46fa0, 0x76a30c5b, 0xcb45590a };
  uint32_t h[5] = { 0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0 }; uint8_t end[64] = { 0x80 }; uint64_t bits = sizeof rom * 8ull;
  for (size_t i = 0; i < sizeof rom; i += 64) block(h, rom + i);
  for (int i = 0; i < 8; i++) end[63 - i] = (uint8_t)(bits >> (8 * i));
  block(h, end); return !memcmp(h, want, sizeof h);
}
static const char *load(const char *path) {                    /* with or without the 16 bytes in front; the file is only read */
  FILE *f = fopen(path, "rb"); if (!f) return "cannot be opened";
  fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, n == (long)sizeof rom + 16 ? 16 : 0, SEEK_SET);
  bool ok = (n == (long)sizeof rom || n == (long)sizeof rom + 16) && fread(rom, 1, sizeof rom, f) == sizeof rom; fclose(f);
  return !ok ? "is not a cartridge of 192 KiB" : right_rom() ? 0 : "is not the American High Speed (its SHA-1 is another one)";
}

/* ---- without a window ---- */
static void put32(FILE *f, uint32_t v) { for (int i = 0; i < 4; i++) fputc(v >> (8 * i) & 255, f); }
static int headless(long frames, const char *press, const char *wav, const char *picture) {
  FILE *w = wav ? fopen(wav, "wb") : 0; uint32_t bytes = 0, hash = 2166136261u; static int16_t s[SOUND_MAX];
  long at = picture ? atol(picture) : -1; const char *name = picture ? strchr(picture, ':') : 0;
  if ((wav && !w) || (picture && !name)) { fprintf(stderr, "cannot write %s\n", wav && !w ? wav : picture); return 1; }
  if (w) { fwrite("RIFF\0\0\0\0WAVEfmt ", 1, 16, w); put32(w, 16); put32(w, 1 | 1 << 16); put32(w, SOUND_HZ); put32(w, SOUND_HZ * 2); put32(w, 2 | 16 << 16); fwrite("data\0\0\0\0", 1, 8, w); }
  for (long i = 0; i < frames; i++) {
    if (press && *press && atol(press) == i) { const char *c = strchr(press, ':'); con.pad[0] = c ? (uint8_t)atoi(c + 1) : 0; press = strchr(press, ','); if (press) press++; }
    con_frame();
    int n = con_sound(s, SOUND_MAX); if (w) { fwrite(s, 2, n, w); bytes += n * 2; }
    for (int k = 0; k < SCREEN_W * SCREEN_H; k++) hash = (hash ^ con_screen[k]) * 16777619u;
    for (int k = 0; k < n; k++) hash = (hash ^ (uint16_t)s[k]) * 16777619u;
    if (i == at) { FILE *p = fopen(name + 1, "wb"); if (!p) return 1; fprintf(p, "P6\n256 240\n255\n"); for (int k = 0; k < SCREEN_W * SCREEN_H; k++) { uint32_t c = con_rgb[con_screen[k]]; fputc(c >> 16, p); fputc(c >> 8 & 255, p); fputc(c & 255, p); } fclose(p); }
  }
  if (w) { fseek(w, 4, SEEK_SET); put32(w, 36 + bytes); fseek(w, 40, SEEK_SET); put32(w, bytes); fclose(w); }
  printf("%ld frames, hash of pictures and sound %08X\n", frames, hash); return 0;
}

/* ---- keys and controllers ---- */
enum { A = 1, B = 2, SELECT = 4, START = 8, UP = 16, DOWN = 32, LEFT = 64, RIGHT = 128 };
static const struct { SDL_Scancode key; uint8_t button; } keys[] = {
  { SDL_SCANCODE_LSHIFT, LEFT }, { SDL_SCANCODE_Z, LEFT }, { SDL_SCANCODE_RSHIFT, A }, { SDL_SCANCODE_SLASH, A }, { SDL_SCANCODE_X, A }, { SDL_SCANCODE_SPACE, A },
  { SDL_SCANCODE_C, B }, { SDL_SCANCODE_V, SELECT }, { SDL_SCANCODE_RETURN, START },
  { SDL_SCANCODE_UP, UP }, { SDL_SCANCODE_DOWN, DOWN }, { SDL_SCANCODE_LEFT, LEFT }, { SDL_SCANCODE_RIGHT, RIGHT } };
static const struct { SDL_GameControllerButton b; uint8_t button; } pads[] = {
  { SDL_CONTROLLER_BUTTON_LEFTSHOULDER, LEFT }, { SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, A }, { SDL_CONTROLLER_BUTTON_A, A }, { SDL_CONTROLLER_BUTTON_B, B },
  { SDL_CONTROLLER_BUTTON_X, B }, { SDL_CONTROLLER_BUTTON_Y, SELECT }, { SDL_CONTROLLER_BUTTON_BACK, SELECT }, { SDL_CONTROLLER_BUTTON_START, START },
  { SDL_CONTROLLER_BUTTON_DPAD_UP, UP }, { SDL_CONTROLLER_BUTTON_DPAD_DOWN, DOWN }, { SDL_CONTROLLER_BUTTON_DPAD_LEFT, LEFT }, { SDL_CONTROLLER_BUTTON_DPAD_RIGHT, RIGHT } };
#define COUNT(a) (sizeof a / sizeof *a)

int main(int n, char **v) {
  const char *path = 0, *press = 0, *wav = 0, *picture = 0; long frames = -1; char found[1024] = "";
  for (int i = 1; i < n; i++) {
    const char *next = i + 1 < n ? v[i + 1] : 0;
    if (!strncmp(v[i], "--", 2) && !next) { fprintf(stderr, "%s needs a value\n", v[i]); return 2; }
    if (!strcmp(v[i], "--frames")) frames = atol(next), i++; else if (!strcmp(v[i], "--press")) press = next, i++;
    else if (!strcmp(v[i], "--wav")) wav = next, i++; else if (!strcmp(v[i], "--picture")) picture = next, i++;
    else if (!strncmp(v[i], "--", 2)) { fprintf(stderr, "%s is not known\n", v[i]); return 2; } else path = v[i];
  }
  if (!path) { FILE *l = popen("ls baserom/*.nes 2>/dev/null | head -1", "r"); if (l) { if (fgets(found, sizeof found, l)) found[strcspn(found, "\n")] = 0; pclose(l); } path = found; }
  if (!*path) { fprintf(stderr, "Give the ROM of High Speed (USA) as an argument, or put it into baserom/.\n"); return 2; }
  const char *wrong = load(path); if (wrong) { fprintf(stderr, "%s %s.\n", path, wrong); return 2; }
  con_power(rom, rom + PRG);
  if (frames >= 0) return headless(frames, press, wav, picture);

  if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER)) { fprintf(stderr, "SDL: %s\n", SDL_GetError()); return 1; }
  SDL_Window *win = SDL_CreateWindow("High Speed", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 256 * 3, 240 * 3, SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
  SDL_Renderer *r = win ? SDL_CreateRenderer(win, -1, 0) : 0;
  SDL_Texture *t = r ? SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, SCREEN_W, SCREEN_H) : 0;
  if (!t) { fprintf(stderr, "SDL: %s\n", SDL_GetError()); return 1; }
  SDL_RenderSetLogicalSize(r, SCREEN_W, SCREEN_H);
  SDL_AudioSpec want = { .freq = SOUND_HZ, .format = AUDIO_S16SYS, .channels = 1, .samples = 512 }; SDL_AudioDeviceID dev = SDL_OpenAudioDevice(0, 0, &want, 0, 0);
  if (dev) SDL_PauseAudioDevice(dev, 0); else fprintf(stderr, "no sound: %s\n", SDL_GetError());
  SDL_GameController *pad = 0; bool full = false, on = true; uint8_t tapped = 0; static int16_t s[SOUND_MAX]; static uint32_t image[SCREEN_W * SCREEN_H];
  const char *limit = SDL_getenv("HS_FRAMES"); long left = limit ? atol(limit) : -1;                                      /* for tests: end by itself */
  double tick = (double)SDL_GetPerformanceFrequency() / 60.0988, due = (double)SDL_GetPerformanceCounter();
  while (on && left--) {
    for (SDL_Event e; SDL_PollEvent(&e);) switch (e.type) {
      case SDL_QUIT: on = false; break;
      case SDL_KEYDOWN: if (e.key.repeat) break;
        if (e.key.keysym.scancode == SDL_SCANCODE_ESCAPE) on = false;
        if (e.key.keysym.scancode == SDL_SCANCODE_F11) SDL_SetWindowFullscreen(win, (full = !full) ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
        for (size_t i = 0; i < COUNT(keys); i++) if (keys[i].key == e.key.keysym.scancode) tapped |= keys[i].button;
        break;
      case SDL_CONTROLLERBUTTONDOWN: for (size_t i = 0; i < COUNT(pads); i++) if (pads[i].b == e.cbutton.button) tapped |= pads[i].button;
        break;
      case SDL_CONTROLLERDEVICEADDED: if (!pad) pad = SDL_GameControllerOpen(e.cdevice.which); break;
      case SDL_CONTROLLERDEVICEREMOVED: if (pad && SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pad)) == e.cdevice.which) { SDL_GameControllerClose(pad); pad = 0; } break;
    }
    const uint8_t *k = SDL_GetKeyboardState(0); uint8_t held = tapped; tapped = 0;                                        /* a press shorter than a frame counts too */
    for (size_t i = 0; i < COUNT(keys); i++) if (k[keys[i].key]) held |= keys[i].button;
    if (pad) for (size_t i = 0; i < COUNT(pads); i++) if (SDL_GameControllerGetButton(pad, pads[i].b)) held |= pads[i].button;
    con.pad[0] = held; con_frame();
    int c = con_sound(s, SOUND_MAX); if (dev && SDL_GetQueuedAudioSize(dev) < SOUND_HZ / 10 * 2) SDL_QueueAudio(dev, s, c * 2);     /* never more than a tenth of a second behind */
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++) image[i] = 0xFF000000u | con_rgb[con_screen[i]];
    SDL_UpdateTexture(t, 0, image, SCREEN_W * 4); SDL_RenderClear(r); SDL_RenderCopy(r, t, 0, 0); SDL_RenderPresent(r);
    due += tick; double now = (double)SDL_GetPerformanceCounter();
    if (due > now) SDL_Delay((uint32_t)((due - now) * 1000 / SDL_GetPerformanceFrequency())); else if (now - due > 6 * tick) due = now;
  }
  SDL_Quit(); return 0;
}
