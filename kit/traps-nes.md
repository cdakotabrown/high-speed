# Traps: the console and 6502 code

**General knowledge, not experience.** Unlike the traps in [traps-tools.md](traps-tools.md), these do not come from our two finished projects, which were SNES games. Confirm one before you build on it: NESdev wiki, Mesen2's source, or a small test ROM.
Those that prove true, and new ones, go into `docs/TRAPS.md`.

## 6502

| symptom | cause | do |
|---|---|---|
| a routine jumps through the wrong pointer | `jmp ($xxFF)` takes its high byte from `$xx00`, not from the next page | same in interpreter and C |
| an indexed read lands somewhere else | `$nn,x` and `($nn,x)` wrap inside the zero page, `($nn),y` takes its pointer's high byte from `$00` after `$FF` | wrap at 8 bits |
| sums wrong by one, always or now and then | no `clc` before `adc`: the carry is left from before, on purpose or not | follow the carry back; keep it |
| decimal numbers come out wrong | `sed` exists, but the 2A03 ignores the D flag in `adc`/`sbc` | binary always |
| "illegal" opcodes in the listing | data taken for code; or code that uses them | check the coverage log. If they did run, implement them |
| code after `jsr` makes no sense | it is data; the routine changes its return address | teach the disassembler that routine |
| a register is written twice | read-modify-write instructions (`inc`, `asl`...) write the old value first | matters for mapper and status registers |
| reading changes something | indexed reads that cross a page read a wrong address first | matters for `$2002`, `$2007`, `$4015`, `$4016` |

## Banks, mapper, RAM

| symptom | cause | do |
|---|---|---|
| a breakpoint on `$8123` stops in unrelated code | many banks run there | set callbacks on the PRG offset with `nesPrgRom` |
| wrong bank after an interrupt, rarely | the interrupt came between choosing a mapper register and writing it | see how the game protects itself: a copy of the bank number in RAM, often |
| tiles are right in one scene and rubbish in the next | CHR banks; or CHR RAM was filled for another scene | compare bank registers as well as memory |
| the split sits one line off | the MMC3 counter: reload rules differ between chip revisions, and it counts edges of A12, not lines | follow what Mesen2 does for this board |
| IRQ never or too often | A12 toggles differently with 8x16 sprites or if background and sprites share a pattern table | compute it from the fetches, not from the line number |
| a byte has two meanings | 2 KiB of RAM, used again in another state | names for each state |
| writes to `$0800-$1FFF` | mirrors of the RAM | mask with `$07FF` |
| differences in the first frames | RAM at power-on is not defined; some games use it as chance | zero it in emulator and program, and write that down |

## Picture

| symptom | cause | do |
|---|---|---|
| the picture jumps after an upload | writes to `$2006` change the scroll | write the scroll after the upload, as the game does |
| the wrong half of a scroll value | `$2005` and `$2006` share one toggle; reading `$2002` resets it | one toggle |
| data from `$2007` comes one read late | reads are buffered, except for the palette | same in the C |
| colours at `$3F10`, `$3F14`... change the background | mirrors of `$3F00`, `$3F04`... | mirror them |
| a sprite is one line too high | OAM holds the line above | +1 |
| more than 8 sprites on a line flicker | on purpose: the game changes the order each frame | keep the limit in parity mode |
| sprite 0 never hits | not at x = 255, not if either pixel is transparent, not with rendering off or in clipped columns | rules from the documents |
| the left 8 pixels differ | background and sprites can be switched off there | the two bits of `$2001` |
| the picture is 224 lines on one screen and 240 on another | televisions hide the edges | compare all 240; let the user choose what is shown |

## Time, pads, sound

| symptom | cause | do |
|---|---|---|
| a wait for `$2002` misses a frame | reading the bit at the wrong moment clears it before it is seen | real behaviour; NMI is what games rely on |
| every other frame is one dot shorter | NTSC, with rendering on | only matters for exact timing |
| button presses that nobody made | DMC's DMA steals a bit from the read of `$4016` | games read twice and compare; replay the settled value |
| the ninth read | after eight bits a standard pad gives 1 | same |
| left and right at once | the cross prevents it, a keyboard does not | decide it in the input layer, not in the game's code |
| sprite upload takes long | OAM DMA halts the CPU for 513 or 514 cycles | count it if you count cycles |
| an effect cuts a note and it never comes back | the player decides who has the channel | part of the player, not of the chip |
| clicks at the start of notes | writing the fourth register of a pulse channel restarts its phase; players avoid writing the same value again | compare writes, *including* those left out |
| length counters off by a frame | the frame counter runs by itself, with 4 or 5 steps, and may raise an IRQ | set up `$4017` as the game does |
