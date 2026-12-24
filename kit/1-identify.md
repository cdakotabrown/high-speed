# Phase 1: identify the ROM, set up the tools

Entry: a ROM in `baserom/`. The result is `docs/ROM.md` and an honest talk with the user.
**The file is the user's. Read it; never change, move, rename or delete it.**

## 1. Protect the ROM first
Before any commit: `git init` if there is no repository, then write `.gitignore` from [templates.md](templates.md#gitignore). Then prove it:
```
git check-ignore baserom/*            # must print the ROM's name
git status --porcelain                # must not show it
```
Work with a copy, `build/base.nes`. Write its SHA-1 into `baserom/base.sha1` with the name of the *rebuilt* file, because `make` checks that one: `<sha1>  build/game.nes`. Note a second SHA-1 without the 16 header
bytes: two dumps of the same cartridge often differ only in the header.

## 2. Read the header
```
xxd -l 16 baserom/<file>
```
An iNES or NES 2.0 file begins with `4E 45 53 1A`. If it does not, stop: headerless, another format, or damaged. Layout from general documentation (NESdev wiki, "iNES" and "NES 2.0"):

| byte | meaning |
|---|---|
| 4 | PRG ROM in units of 16 KiB |
| 5 | CHR ROM in units of 8 KiB; 0 = the board has CHR RAM only |
| 6 | bit 0 mirroring (0 horizontal, 1 vertical; without meaning if the mapper controls it), bit 1 battery, bit 2 a 512-byte trainer follows, bit 3 four screens, bits 4-7 low half of the mapper number |
| 7 | bits 4-7 high half of the mapper number; bits 2-3 equal to 2 (`$08` when masked with `$0C`) = NES 2.0 |
| 8 and up | in NES 2.0: more mapper bits, submapper, PRG RAM, CHR RAM, region. In plain iNES mostly unused, sometimes rubbish in old files |

mapper = `(byte 6 >> 4) | (byte 7 & $F0)`. File size must be 16 + PRG + CHR (+ 512 with a trainer).

Plain iNES says nothing reliable about region or CHR RAM size. Mesen2 has a database that **overrides the header** for ROMs it knows (`Nes.DisableGameDatabase` is false by default): compare its idea, seen in
`emu.getState()` and the memory sizes, with the header, and write down both.

## 3. What is expected, and what if it is different
**To be confirmed from the header, not from here:** this game is believed to be on the board **TQROM, iNES mapper 119**: an MMC3 with CHR ROM *and* 8 KiB of CHR RAM. The NESdev wiki lists High Speed among the TQROM games
(https://nesdev.org/wiki/TQROM) and gives 128 KiB as the board's most PRG ROM. The ROM itself had not been seen when this was written.

If it is mapper 119, then from general knowledge:
- PRG in banks of 8 KiB; two are switchable, the last one is always at `$E000`, and the one before it sits at `$C000` or `$8000`, depending on the mode bit.
- CHR in windows of 2 and 1 KiB; one bit of the bank number chooses ROM or RAM. In Mesen2's source, bank numbers `$40-$7F` are the RAM.
- Mirroring is a mapper register, so the header's bit means nothing.
- A scanline counter can raise an IRQ, clocked by the picture chip's address line A12.

| if the header says | then |
|---|---|
| 119 | go on as planned |
| 4 | an MMC3 board; probably an old header, or another version. Mesen2's database may correct it. Ask whether CHR RAM is used |
| another number | the plan stands, but banks, IRQ and mirroring in all pages here must be read again with the NESdev page of that mapper |
| 0 | no banks: simpler |
| PAL region | other timing: 312 lines, other clock. Everything here is written for NTSC (262 lines, about 60.1 pictures a second) |

Then read the vectors at the end of the last PRG bank: NMI, RESET, IRQ at `$FFFA`, `$FFFC`, `$FFFE`.

## 4. Say what fits
Give the user this in plain words: *fits*, *fits with extra work* or *poor choice*, and which parts are new.

| part | state |
|---|---|
| way of working, swarm, verification, front end, saved states | proven on two SNES games; nothing in it depends on the console |
| emulator without a window, scripts in Lua, coverage log | Mesen2 runs NES games; the names were tried with a small test ROM ([tools.md](tools.md)) |
| assembler, linker | cc65's own field; unofficial opcodes with `.setcpu "6502X"` were tried |
| disassembler, 6502 interpreter, renderer, sound, mapper in C | **must be written.** The SNES ones do not fit |
| comparison with real hardware | nobody has done it |

Look also for these early; they change the plan:
- **Where does the logic run?** In a main loop that waits for the NMI, or *inside* the NMI? Look at the NMI vector's code. Where is a frame's logic over?
- **How are banks switched?** One routine, or register writes everywhere? Is the number kept in RAM?
- **What does the picture do in mid-frame?** IRQ, sprite 0, writes to `$2005/$2006` while the picture is drawn. A table higher than the screen with a fixed score line suggests a split.
- **Is there code in RAM?** `tools/lua/ram_exec.lua`, adapted.
- **Are samples played** (DMC)? They disturb controller reads ([traps-nes.md](traps-nes.md)).

## 5. Tools
Take over scripts as [tools.md](tools.md) says. Check, and put the output into `docs/ROM.md`:

| check | proves |
|---|---|
| `tools/bin/ca65 --version` | the assembler is there |
| a Lua script that prints a line at frame 60 and calls `emu.stop(0)` | the emulator runs without a window |
| the same seed twice: hash of `nesInternalRam` at frame 1000 | runs are reproducible |
| seed 1 and seed 2: different; with and without input: different | **input really reaches the game.** The NES has a controller setting of its own, and it starts empty |
| pictures at frames 300, 900, 1800, looked at | the game gets somewhere |

## Exit check
- `git check-ignore` finds the user's file; nothing extracted shows in `git status`; the user's file still has its first SHA-1.
- The five tool checks pass.
- `docs/ROM.md` exists ([template](templates.md#docsrommd)); mapper, sizes, mirroring and region each have a source; header and emulator agree, or the difference is explained.
- `CLAUDE.md` has the game's data.
- **The user has read the verdict** and said what interests them and how far to go. Write it into `docs/DECISIONS.md`.
