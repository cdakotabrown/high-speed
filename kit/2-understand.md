# Phases 2 to 6: from the ROM to readable C

Order: coverage log → rebuilt ROM → graphics and data → names and documents → C. The first four feed each other; expect to come back to the log many times.

---
## Phase 2: which bytes are code
**Entry:** phase 1 passed.

Mesen2 keeps a code/data log: a byte of flags for each byte of PRG ROM. `$01` code, `$02` data, `$04` jump target, `$08` start of a subroutine (interrupt handlers too), `$80` read as a DMC sample. CHR ROM has a log of
its own: `$01` = was drawn. Tiles that the program copies itself do not show there. There are no register widths to learn; a 6502 instruction has one length.

**The log does not say at which address a bank was running.** Log that, too: an exec callback notes the pair (PRG offset, CPU address / `$2000`). `emu.convertAddress(pc)` gives the offset. The result is `cfg/banks.txt`: for each 8 KiB
bank its address. A bank seen at two addresses needs a decision; tell the user if it happens.

Work:
1. Random input over several seeds, and a run without input for the attract mode. OR the results.
2. **Scenarios**: scripted keys, bytes of RAM changed from a certain frame on. In a pinball game a random player loses the ball at once: hold the ball in play (change its position before it drains, or the number of balls), start at later
   stages, place it above each target.
3. Look for the makers' own help: test modes, button codes on the title, a level byte.
4. Repeat when a new system is understood: knowledge makes better scenarios.
5. Keep the log as a text file of offsets and flags, without any byte of the ROM, so that it can be committed.

**Exit check:** two more seeds of every scenario add no new code bytes; every bank with code has an address; a list names the game states and table parts that were reached *and those that were not*.

Traps: "new bytes" counts of single runs mean little, since Mesen2 keeps its own log between runs. Never treat "not seen" as "data".

---
## Phase 3: a ROM built from source
**Entry:** a first log. **Tools:** a disassembler that you write, ca65, ld65.

"Matching" means assembly source. NES games of this time were as a rule written in assembly; a C version can only be *checked by behaviour*, never be byte-equal.

- One file for each PRG bank, assembled at the address where it runs. The linker file has one area for each bank, in file order, then the CHR ROM as `.incbin`. The 16 header bytes can be written out: they are facts, not contents.
- Bytes seen as code are decoded. Follow branches and calls into bytes nobody has seen run and mark those lines with `?`. Everything else is `.incbin` from the ROM.
- **An address below `$C000` or `$E000` means nothing without its bank.** For `jsr $8123` find out which bank is there: from the log of the call, or from the switch before it. Labels carry the bank: `b3_8123`. If it cannot be
  known, leave the number.
- **Names live in `cfg/`, never in the generated files.**
- The code of a 6502 that looks wrong is often right: see "Jump tables and tricks" below.
- `da65`, which comes with cc65, disassembles with a file that lists ranges and names. It can be a quick start; not tried here.

**Exit check:** `make` ends with the SHA-1 of the whole file, header included. Regenerate from nothing and get it again.

Traps: zero page or absolute: `lda $0010` may stand in the ROM as three bytes; write `a:` and `z:` always. Some unofficial opcodes have several codes for the same instruction (`$EB` is `sbc #`): emit those as `.byte`. A match proves that the bytes are
right, not that anybody understood them; report the number of decoded instructions next to "OK".

### Jump tables and tricks
General knowledge of 6502 code; look which of them this game uses, and teach the disassembler each one.

| pattern | what it is |
|---|---|
| push two bytes, then `rts` | a jump; the table holds *address minus one* |
| `jmp ($nnnn)` through zero page or RAM | dispatch; the pointer was filled from a table, often split into low bytes and high bytes |
| `jsr` to a routine that pulls its return address | data, often a jump table, follows the call; it returns behind it, or never |
| `.byte $2C` before an instruction | `bit` swallows the next two bytes: two entries into one routine |
| a branch that is always taken | shorter than `jmp`; what follows is no code by that way |
| a tail `jmp` into a routine | no `rts`; the caller returns from there |
| a bank switch between | the code after it runs in another bank at the same address |

---
## Phase 4: graphics and data
**Entry:** the ROM is rebuilt.

1. Sort the CHR ROM: 16 bytes a tile, two planes. The bank registers of captured scenes say which tiles are used together; palettes are in `nesPaletteRam`.
2. If there is **CHR RAM**, something fills it: a copy from PRG ROM, an unpacker, or tiles drawn by the program. Log writes to `$2007` with the source, in vblank and with the screen off.
3. Screens and the table: nametables (960 bytes of tiles, 64 of attributes) are often packed, mostly by simple run lengths or by blocks of blocks. Write the unpacker, compare with `nesNametableRam`.
4. If data must go back into the ROM, write the packer, too, and test it on every blob. If the maker's packer cannot be matched, leave blobs as `.incbin`.
5. DMC samples lie at `$C000-$FFFF` in steps of 64 bytes; flag `$80` of the log finds them.

**Exit check:** all of PRG and CHR is in one table: code, known data, unknown data, with sizes that add up; unpack and pack again gives the same bytes for every blob, or it is listed as raw; `make` still matches.

Trap: tables that are read past their end, into code. The game may depend on it.

---
## Phase 5: memory map, names, documents
**Entry:** the ROM is rebuilt. First **one** mind does the kernel: reset, NMI, IRQ, main loop, state dispatch, bank switching, pads, random numbers, the buffer for picture uploads. Everybody else needs these names. Only then can several agents help
([swarm.md](swarm.md)).

- `tools/lua/watch.lua`, adapted, prints every change of chosen bytes with the address of the writer. Change a byte and look at the screen. That is how most names were found in the earlier projects.
- **There are only 2 KiB of RAM, so bytes are used twice.** An address can mean one thing in play and another on the title. Name it for each state, and say so.
- Objects are mostly *arrays of one field* indexed by X or Y, not structures: `EnemyX = $0300, 8 bytes`. Write the table that way.
- 16-bit numbers are often split into two arrays; positions have fraction bytes. Write down unit and size of every number.
- There is no decimal mode: scores are usually one digit in a byte.
- `docs/<area>.md` ([template](templates.md#docsareamd)) says what the game *does*, and lists bugs of the original, dead code and open questions.

**Exit check:** `make disasm && make` still matches with the names; no unnamed label is left that two or more places call; every range of code belongs to an area document; the ball has its own.

---
## Phase 6: readable C, area by area
**Entry:** the area is documented. Read [verification.md](verification.md) first. Skip this phase if the user chose documents only.

**Style:** a real name for each function, with the original's bank and address above it. Comments say what the game does and in which units. No variables named after registers, no `goto` copied from branches. Quirks are kept and explained.

**Memory model:** the C works on `u8 ram[0x800]` and reads ROM data by bank and address through small functions. It keeps **no** state in variables of its own. This one rule makes the comparison, saved states and rewind possible.

**Test:** captures from real play (registers, RAM and mapper registers at entry and exit), and invented states with the ROM's own routine in a 6502 interpreter beside the C. PASS, FAIL or NODATA; **NODATA is not a pass**.

**Exit check:** all areas together link and pass, with no NODATA that lacks a written reason; a coverage tool lists each instruction of the original that no passing comparison ran, and each has a reason.

Traps, from general knowledge: the carry that a routine *returns* and the caller adds; a missing `clc` that makes every sum one too large, and the game is tuned for it; signed compares built from `eor`, `bvc`; 8-bit wrap in `($nn),y` and `$nn,x`; the
`N` flag tested after `ldy`.

---
## The ball
Advice, not knowledge of this game's code. A pinball game *is* its ball. Give it an area of its own, `ball`, with one owner, and take it first if the user cares about play.

**What to find out and write down**
- Position and speed: how many bytes, how much fraction, which sign. One step per frame, or several small ones?
- The order within a frame: gravity, speed limit, move, collision, bounce, flippers. The order is part of the result.
- How the table is stored for collision: tiles with a type, a bitmap, slopes with an angle, tables of normals. Does it depend on the screen, so on scrolling?
- Flippers: positions, how a moving flipper gives speed, what happens when the ball lies on it.
- What else moves the ball: bumpers, slingshots, magnets, holes, tilt, the plunger. Where does chance come in, and when is the random number drawn?
- What happens in a frame that takes too long?

**How to test it**
1. Each routine alone: captures, then invented states. The input space is small enough to be thorough: every pixel of the table with a grid of speeds and all flipper positions, C against the ROM's code.
2. Whole flights: from a captured state, let both run frame by frame until the ball drains; compare position, speed and random state after *every* frame.
3. Many seeds with random flipper presses in lockstep with the emulator.
4. Note the **first** frame that differs and look only there. After one wrong bit the rest of the ball's way means nothing.
5. Search for the odd places on purpose: corners, two surfaces at once, highest speed, the ball inside a flipper. The original may let it through or catch it for ever; keep that in parity mode and document it.

**What it means for the PC program:** never compute the ball in floating point, never in more or fewer steps, never with another rate of pictures. Read the pads where the original does; a press one frame earlier is a different shot. A recording of
button presses, replayed from the start to the last ball with the same score, is the best single test this project can have.
