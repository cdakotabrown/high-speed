# Phases 7 to 10: the game as a PC program

Both ways below reached a program that matches the original in every recorded run, **on the SNES**. On the NES neither has been tried by us.

---
## Phase 7: recompiler or hand-written C
A decision for the user, with your recommendation.

| | machine-translated | written by hand |
|---|---|---|
| how | a script turns each decoded instruction into a C statement | every routine becomes readable C, tested against the ROM |
| needs | complete coverage; every indirect jump resolved; an exact clock | documents for every area; function tests |
| first picture | soon after the disassembly | when nearly all of the game is written |
| explains the game | no | yes |
| new rules, wide view, editor | hard | natural |
| fails when | it reaches code nobody decoded | a routine is wrong: found by lockstep |

**What the NES changes for a recompiler**
- **Banks:** the same CPU address is different code at different times. Translate each routine once for each *bank*, and look it up by (bank mapped there now, address). A direct `jsr` inside a bank or into a fixed bank can be a plain call; one into a
  switchable window needs the look-up, unless the bank is known for certain.
- **A bank switched away under the running code** goes on in the new bank. Rare, but the translated code must check after each write to the mapper from a switchable bank.
- **Jumps through `rts`, `jmp ($nn)` and tables after `jsr`** must return to the dispatcher with the real address. So the translated code keeps the 6502 stack in `ram[$100-$1FF]` exactly, instead of using C's.
- **Instructions inside instructions** (`$2C` trick) are two entries that both must exist.
- **Code in RAM** cannot be translated beforehand: handle each case by hand, or keep a small interpreter for it.
- **Timing** counts for more than on the SNES: splits by counted loops, sprite 0 and scanline IRQ. Count every CPU cycle, page crossings and DMA included.
- The program is small, at most 128 KiB if the board is what we think. An interpreter would be fast enough on any PC; a recompiler gains little speed and mostly exactness that an emulator already has.

**What it changes for hand-written C:** nearly nothing. Bank switching disappears: a function is a function. Data reads name their bank. It must be known which routine runs in the IRQ, and at which line.

**Recommendation:** by hand. The game is small, the user wants to understand it, and the parts of real interest (the ball, the table) are worth reading. Use a recompiler only if the user wants nothing but to play it, and tell
them that a good emulator does that already.

**Exit check:** the decision and its reason stand in `docs/DECISIONS.md`.

---
## Phase 8: the runtime
**Entry:** the C of the main flow exists. Build a program **without a window** first; all tests use it.

| part | job |
|---|---|
| host | RAM, registers, pads, mapper state; runs one frame in a fixed order: safe moment → draw → show and wait → read pads → NMI handler → logic |
| coroutine | only if the game waits for a frame from inside nested calls |
| picture | background, sprites, palette; splits |
| sound | phase 10 |
| headless | command line: ROM, key script, number of frames, hashes, dumps, pictures |

If the logic runs inside the NMI, the order is different; copy what the game does.

**Picture**, from general knowledge of the 2C02:
- 256x240, a background of 8x8 tiles from nametables, one of four palettes for each 16x16 pixels, 64 sprites of 8x8 or 8x16, 8 on a line, sprites overlapping by their number in OAM, not by their "behind the background" bit alone. 64 colours, grey and
  emphasis bits. No colour maths, no windows, no HDMA.
- **The scroll is one 15-bit register that is also the address for `$2006`.** Splits write to it in mid-picture, in an odd order. Keep the registers `v`, `t`, fine X and the write toggle as the documents describe them; do not keep "scroll X, scroll Y".
- Draw line by line, with the register values *of that line*. Log all writes to `$2000`, `$2001`, `$2005`, `$2006` and the mapper with line and dot over all scenes; that shows what the renderer must be able to do.
- Splits by IRQ: in hand-written C the renderer calls the game's IRQ routine when it reaches the line. The line follows from the mapper's counter, which is clocked by address line A12 and so depends on which pattern table background and sprites use.
- Compare with Mesen2 in every pixel.

**Endless loops:** waits for `$2002` never end if nothing sets the bit. Replace each by what it waits for.

**Exit check:** the headless program plays the attract mode and one scripted game to the last ball; two runs give the same hashes; sanitizers say nothing; pictures at 20 chosen moments equal the emulator's, or the differences are listed.

---
## Phase 9: lockstep with the original
**Entry:** the headless program runs. This check carries all others. Read [verification.md](verification.md).

1. Find the point where a frame's logic is over.
2. A Lua probe in Mesen2 writes a log for a scenario: the pads *as the game took them*, any other answer from outside that logic depends on, changes the scenario makes to RAM, and after each logic frame a hash of `nesInternalRam` without the stack page's
   unused part. Every few frames also `nesNametableRam`, `nesPaletteRam`, `nesSpriteRam`, `nesChrRam`, `nesWorkRam` if there is any, and the bank registers.
3. The program replays the log and stops at the first hash that differs. The tool then dumps both and names the bytes and who wrote them last.
4. Count logic frames, not pictures: a frame that takes too long shows twice in the original.
5. Pictures of every Nth frame; writes to `$4000-$4017` of each frame, in order.
6. RAM is so small that you can hash all of it after *every* frame. Do that.

**Exit check:** every scenario, three seeds, identical to the end; the list of what is not compared is short and each entry has evidence; whole games to the last ball with the same score; every table part and bonus round was visited.

---
## Phase 10: sound
There is **no second processor**, no upload and no separate sound program. The music player is 6502 code in the ROM, called once a frame: an area like any other. Its output are writes to `$4000-$4017`.

1. **Player in C:** document its formats (songs, instruments, effects, who wins a channel) and port it. The check is exact: each frame's register writes, in order, equal the original's.
2. **The sound chip:** two pulse channels, triangle, noise, DMC, and the frame counter that clocks envelopes, lengths and sweeps. Write a small one, or take one with a licence that fits. The channels mix *non-linearly*. Compare its output with
   Mesen2's; say how close it is, and do not claim bit-exactness that you have not measured.
3. **DMC:** its samples are read by DMA, which halts the CPU for a few cycles. In the original that can spoil controller reads, so games read the pads twice. In the program nothing is spoilt, but parity needs the values the game *settled on*.
4. If the player runs in the NMI, it goes on while the logic lags. Then it does not belong into the logic frame.

**Exit check:** all songs and effects start, stop and loop; register writes identical over all scenarios. Then **a person listens**. Write down that somebody did, or that nobody has.
