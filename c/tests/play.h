/* The input for the test runs, by seed; shared by the referee and the twin. Needs N (nes.h) and nothing else.
 * seed % 4 == 1: a game as it is, from the power switch. The others pass through all menus, end balls early and bring points;
 * seeds 5 to 8 (mod 8) go from bonus stage to bonus stage. Seeds from 100 on: play in which something rare happens every few
 * seconds (a thing on the table, more balls, speech, a path, a save), so that all rules come up; what follows is the game's own.
 * Seeds from 200 on: only things on the table, one every seven seconds. Seeds from 300 on: bonus stages, and the panels at the race track
 * soon give what they have. */
static u32 ps; static u32 prnd(void) { ps = ps * 1103515245 + 12345; return ps >> 16; }
/* Input, and what gets the game to its later parts sooner: from seed 2 on a ball ends after some 15 seconds and brings points. */
static int seed;
static u8 rail_length(int path) { u8 n = rom8(0, 0xBB04 + path); return n ? n : 1; }       /* read from the player's ROM */
static int last_rare;
static void rare(int k, u8 *r) {
  last_rare = k;
  static const u8 things[] = { 0, 8, 1, 0x0B, 2, 4, 3, 0x19, 4, 0x1C, 5, 0x0D, 6, 0x18, 7, 0x1D };
  static const u8 pairs[] = { 3, 0x0C, 0x70, 0x30, 0x81, 0x92, 0xA3, 0xD0 };
  static const u16 ball[] = { 0x3B7, 0x3BA, 0x3BD, 0x3C0, 0x3C3, 0x3C6, 0x3C9, 0x3CC, 0x3CF, 0x3D2, 0x3D5, 0x3E1, 0x3E4, 0x3E7, 0x3EA, 0x3ED, 0x3F0, 0x3F3, 0x3F6, 0x3F9, 0x3FC, 0x3FF, 0x402, 0x405, 0x40B, 0x40E, 0x411, 0x414, 0x417, 0x41A, 0x42F, 0x432, 0x435, 0x438, 0x43E, 0x441, 0x444, 0x447, 0x44A, 0x44D, 0x57F, 0x645, 0x670, 0x6F3, 0x792, 0x799, 0x79C, 0x7A2 };
  int j = k / 14, b = j % 3;
  switch (k % 14) {
    case 0: case 3: case 6: case 9: if (r[0xC8] & 0x80) { r[0xC7] = things[(k / 3 + seed) & 15]; r[0xC8] = 2; r[0xD2] = 0; r[0xAC] = k & 3; r[0x8B] = 0; } break;
    case 1: r[0x96] = j % 5; r[0xB0] = j & 3; break;
    case 2: r[0xC4] = pairs[j & 7]; r[0xD1] = 1; if (r[0xC4] & 0x80) r[0xF9] = 0x40 | (1 + j % 5); break;
    case 4: case 7: case 10: for (int c = 1; c < 3; c++) if (r[0x408 + c] && !r[0x408]) {                     /* one more ball, next to the first */
        for (unsigned i = 0; i < sizeof ball / sizeof *ball; i++) r[ball[i] + c] = r[ball[i]];
        r[0x408 + c] = 0; r[0x3C3 + c] += j & 1 ? 9 : -9; r[0x3B7 + c] ^= 1; break; } break;
    case 5: if (j % 3 == 2) { r[0xAC] = 5 + j / 3 % 2 * 2; r[0xB1] = 0; r[0xBA] = j % 3; r[0xF2] = 1; if (!r[0x408 + b] && r[0x3F6 + b]) { r[0x3F3 + b] = j & 4 ? 1 : 3; r[0x3FC + b] = 0x20; r[0x3FF + b] = 0x80; r[0x402 + b] = 1; r[0x444 + b] = 0; } break; }
      r[0xAC] = 4; r[0xBA] = 1 + j % 2; r[0xB6] = 1; r[0xF2] = j & 1; r[0xA7] = 0; break;
    case 8: r[0xC2] = j & 1; r[0xC3] = j >> 1 & 1; r[0x9C] = j >> 2 & 1; r[0x9D] = j & 1; r[0x9B] = 0xF8; break;
    case 11: if (j & 1) r[0xFB] = 0x40; else if (j & 2) { r[0x56D] = 3; r[0x582] = r[0x583] = 5; r[0x56E] = 0; } else { r[0x92] = 0; r[0x94] = r[0x95] = 7; } r[0xEA] = 2; r[0xAB] = j % 6; break;
    case 12: r[0x7B] = j % 38; r[0x7C] = 90; r[0xD9] = 0; r[0xCC] = 0; r[0xE7] = 0; break;
    case 13: if (!r[0x408 + b] && (r[0x3F6 + b])) {               /* the ball gets onto one of the paths */
        int way = j % 18; int l = 0;
        r[0x3FC + b] = 0;
        if (way < 5) { r[0x3F3 + b] = way; l = rail_length(way); } else if (way == 5) { r[0x405 + b] = 0; l = rail_length(6); } else if (way == 6) r[0x3ED + b] = 0; else if (way == 7) r[0x3F0 + b] = 0;
        else if (way < 11) { r[0x447 + b] = way - 8; l = rail_length(9); } else if (way < 15) r[0x799 + b] = way - 11; else { r[0x42F + b] = way - 15; r[0x432 + b] = 0x34; }
        if (l) r[0x3FC + b] = l / 2;
        r[0x3FF + b] = 0x80; r[0x402 + b] = 1; } break;
  }
}
static void play(int f) {
  static int left, held; u8 *r = N.ram, st = r[4];
  if (f == 0) { left = 0; held = 0; }
  static int visit, since, event; since = st == 0x48 ? since + 1 : 0;
  if ((seed < 100 && (seed + 3) % 8 < 4) || seed >= 300) {                                       /* from bonus stage to bonus stage */
    if (!st && f > 1700 && f % 100 == 99 && !r[0x8B]) {
int k = visit++ + seed;
      r[0xE6] = k % 5 < 2 ? 0 : k % 5 < 4 ? 1 : 2 + (k / 5 & 1); r[0xD0] = 1 + k / 2 % 3; r[0xDE] = (k / 5 * 3 + k) & 7; r[0xEF] = (k / 5 + k) % 6 * 4; r[0x97] = 1 + k % 9; r[0xFC] = k & 1;
      r[4] = 0x40; r[0xCA] = r[0xCB] = 0; r[0xC9] = 0x78; r[0x0B] = 0;
    }
    if (seed >= 300 && st == 0x48 && since % 200 == 199) for (int i = 0; i < 8; i++) if (r[0x445 + i] && !(r[0x445 + i] & 0x80)) r[0x445 + i] = 1;      /* the panels at the track have nearly got enough */
    if (st == 0x48 && since == 90 && visit % 3) r[0x6A5] = 8;   /* its title is over sooner */
    if (st == 0x48 && since == 300 && r[0x6AD] & 0x80 && visit / 3 % 2) r[0x3F2 + visit % 4] = 8;    /* a car is nearly there */
    if (st == 0x48 && since == 400 && (visit / 3 % 2 == 0 || since == 1200) && r[0x7B0] > 3) r[0x7B0] = 3;
    if (st == 0x48 && since == 300 && visit / 3 % 2 && !r[0x6AD]) for (int i = 0; i < 31; i++) if (r[0x3EF + i] == 2 && r[0x7B3] > r[0x3EE] + 1 && r[0x3C3 + i] & 0x80) { r[0x3EF + i] = 0; r[0x7B3]--; }
    if (st == 0x48) { if (left-- <= 0) { held = (prnd() % 100 < 60) << 7 | (prnd() % 100 < 35) | (prnd() % 100 < 35) << 1 | (prnd() % 100 < 30) << 6; left = 1 + prnd() % 20; } N.pad[0] = held; return; }
  }
  if (seed >= 100 && seed < 300) {                             /* what is rare */
    if (st >= 0x06 && st < 0x1C) { N.pad[0] = f % 60 < 3 ? 8 : 0; return; }
    if (st >= 0x34 && st < 0x3A) { N.pad[0] = f % 40 < 3 ? 8 : 0; return; }
    if (seed >= 200) {                                         /* only things on the table, one after the other, each with time to do what it does */
      if (!st && f % 400 == 399 && r[0xC8] & 0x80 && !(r[0xD2] | r[0xFB])) { r[0xC7] = (event++ + seed) & 7; r[0xC8] = 2; if (r[0xAC] >= 5) r[0xAC] = 0; }
      if (seed >= 208) for (int i = 0; i < 3; i++) if (!st && r[0x67B + i] == 0x17 && r[0x673 + i] == 0x50 && !(r[0x79F + i] & 0x80)) r[0x094] = 12;      /* it is shaken off half way */
      for (int i = 0; i < 3; i++) if (!st && r[0x67B + i] == 0x17 && r[0x673 + i] == 0x78 && r[0x79F + i] & 0x80) for (int b = 0; b < 3; b++) if (!r[0x408 + b] && r[0x3F6 + b] && r[0x79C + b] & 0x80) {   /* the snatcher waits: a ball comes near */
        { int y = 0x100 + r[0x677 + i] + 0x17 + f / 25 % 5; r[0x3C3 + b] = r[0x673 + i] + f % 25 - 12; r[0x3D5 + b] = y >> 8; r[0x3D2 + b] = y; } r[0x3BA + b] = r[0x3BD + b] = r[0x3C9 + b] = r[0x3CC + b] = 0; break; }
    } else if (!st && f % 90 == 89) rare(event++ * 5 + seed * 37, r);
  }
  else if (seed % 4 == 1) { if (f < 1900) { N.pad[0] = (f >= 1500 && f < 1505) || (f >= 1620 && f < 1625) ? 8 : 0; return; } }
  else {
    int quiet = seed % 16 == 4 ? 6000 : seed % 4 == 2 ? 300 : 1200;
    if (st == 0x16 && f > quiet) { static const u8 y[] = { 0x18, 0x30, 0x48, 0x60 }; u8 want = y[(seed + f / 9000) & 3]; N.pad[0] = r[0x14] < want ? 32 : r[0x14] > want ? 16 : f & 1 ? 8 : 0; return; }
    if (st >= 0x06 && st < 0x1C) { N.pad[0] = f > quiet && f % 90 < 3 ? 8 : 0; return; }
    if (st >= 0x34 && st < 0x3A) { N.pad[0] = f > quiet && f % 40 < 3 ? 8 : 0; return; }
    if (!st && f % 900 == 899 && !r[0xD0]) {
      u32 k = prnd(); r[0x8B] = 1; r[0x5C] = k % 5; r[0x564] = 1 + k % 69; r[0xEA] = k % 6; r[0xE7] = k % 3 ? 0 : 1 + k % 69; if (k % 5 == 0) r[0x5B] = 1; if (k % 7 == 0) r[0xC4] = 0xFF; if (k % 5 > 1) r[0x04D] = 2;
      for (int i = 0; i < 4; i++) r[0x600 + 4 * (r[0x4C] & 3) + i] = i ? prnd() % 100 : prnd() % 12;
    }
  }
  if (left-- <= 0) {
    int x = prnd() % 100; held = 0;
    if (st == 0x24) { static const u8 b[] = { 1, 1, 64, 128, 32, 16 }; held = prnd() % 2 ? b[x % 6] : 0; left = 1 + prnd() % 6; }
    else if (x < 12) { held = 1; left = 40 + prnd() % 90; }
    else { held = (prnd() % 100 < 40) | (prnd() % 100 < 40) << 6 | (prnd() % 100 < 12) << 1 | (prnd() % 100 < 8) << 7 | (prnd() % 100 < 8) << 5 | (seed % 4 != 1 && prnd() % 100 < 4) << 3; left = 2 + prnd() % 22; }
  }
  N.pad[0] = held;
}
