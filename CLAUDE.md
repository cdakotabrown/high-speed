# High Speed (NES): matching disassembly and PC port

## Goal
Understand the NES game **High Speed**: a disassembly that rebuilds the ROM byte for byte, documents and readable C that explain its systems, and a native PC program that behaves like the original.
The user cares most about: how the game works (no single system was named). Goes as far as: the whole game in C and a PC program that runs on it, see `docs/DECISIONS.md` 5 and 6.

**The method was proven on two SNES games and is untested on the NES.** Statements about NES hardware in `kit/` are general knowledge unless marked otherwise: confirm them with the NESdev wiki, the
Mesen2 source or a test before you build on them.

## If the user says "start"
1. Look into `baserom/`. If it is empty, say that the ROM goes there and stop. **The file in it is the user's: never change, move, rename or delete it**, and never look for a ROM elsewhere.
2. If `docs/ROM.md` does not exist, do [kit/1-identify.md](kit/1-identify.md) from top to bottom, then **stop and tell the user** what the cartridge is, what fits and what does not.
3. Otherwise read the status table below and `docs/DECISIONS.md`, and go on with the first phase whose exit check does not pass. Run that check; do not trust the table.

"go on" means step 3. If `build/handoff/` has notes that are newer than the last entry of the status table, a session was cut off: read them first.

## Which file to read when
Load only what the work at hand needs.

| when | read |
|---|---|
| first session, header, tools, git | [kit/1-identify.md](kit/1-identify.md) |
| coverage log, disassembly, graphics, names, documents, C per area, the ball | [kit/2-understand.md](kit/2-understand.md) |
| choosing recompiler or hand-written C; runtime, lockstep, sound | [kit/3-pc-program.md](kit/3-pc-program.md) |
| window, saved states, Enhanced, asset files, mods, packages, publishing | [kit/4-player.md](kit/4-player.md) |
| before starting any agent | [kit/swarm.md](kit/swarm.md), then copy from [kit/briefs.md](kit/briefs.md) |
| before writing a test, or saying that something is right | [kit/verification.md](kit/verification.md) |
| something behaves strangely | [kit/traps-nes.md](kit/traps-nes.md) (the console), [kit/traps-tools.md](kit/traps-tools.md) (Mesen2, ca65, compilers, Windows, WSL) |
| looking for a script, or adapting one to the NES | [kit/tools.md](kit/tools.md) |
| making a new document, name file, table | [kit/templates.md](kit/templates.md) |

## Hard rules
1. **Never commit ROM bytes or anything extracted from them**: no ROM, graphics, sound, text, maps, memory dumps, recordings, screenshots, and not the generated disassembly either.
   All of that lives in ignored folders. Look at `git status` and at the staged files before each commit.
2. **Commit and push only when the user says so.** An earlier yes does not cover the next push.
3. **No personal details in anything that can be published**: no real name, no email address, no path of this computer. Use the name and address the user chose for it.
4. **Report what happened.** A failed, skipped, interrupted or never written check is reported as that, with its output. Numbers are given as the tool printed them.
5. **Never make a check pass by comparing less.** Each thing left out of a comparison has a written reason and evidence ([kit/verification.md](kit/verification.md)).
6. **Never edit generated files.** Names, entry points and tables go into `cfg/`, then regenerate.
7. **The original's behaviour is the reference, bugs included.** A bug is documented and kept. A way out of it may exist only outside parity mode.
8. **The ball is sacred.** Nothing added to the program may change its movement by the smallest unit. A tiny difference makes another game.
9. **Do not touch other projects** on this computer. Read them only as [kit/tools.md](kit/tools.md) allows, or if the user has pointed there.
10. A guess is written down as a guess ("probably"). A thing nobody looked at is written down as open.
11. No big group of agents, and no workflow, without the user's own words asking for it.

## The game
From `docs/ROM.md`: mapper 119 (TQROM), PRG 128 KiB, CHR ROM 64 KiB, CHR RAM 8 KiB, no work RAM, mirroring by the mapper, NTSC. RESET `$FFD6`, NMI `$FF4F`, IRQ `$FF82`. Logic runs in the NMI; a frame's logic is over at F:FA70.
Fixed PRG banks: 14 at `$8000`, 15 at `$E000`. Switchable: pairs at `$A000` (even) and `$C000` (odd), changed by F:FFDE. Start reading at `docs/how-it-works.md` and `c/frame.c`.

## Commands
A command goes into this table when it exists and works, not before.

| command | does | exists |
|---|---|---|
| `tools/setup.sh` | builds assembler and emulator inside the project | yes |
| `make` | assembles, links, compares the SHA-1 with the ROM | yes |
| `make disasm` | regenerates `src/` from the ROM, the code map and `cfg/` | yes |
| `make pc`, then `build/high-speed` | the PC program; headless with `--frames N`, see `docs/pc.md` | yes |
| `make test` | ROM rebuilt; the C compared with the ROM's code: calls, whole games, pictures of the PC program; writes `docs/coverage.md` (1.5 minutes) | yes |
| `make free` | the PC program next to the ROM from the power switch, same buttons, nothing put right on the way: 6 short games (25 seconds); seeds from 1000 play better and still find differences; `tools/free.sh <frames> <seeds>`, see `docs/pc.md` | yes |
| `make spoil` | plants 46 mistakes in a copy of the C, each must be noticed (6 minutes on an idle machine, `JOBS=16` for more at once; `ONLY='^42$' tools/spoil.sh` for some) | yes |
| `cd docs/wiki/example && make`, `make test MESEN=...` | the wiki's starter table: new code, nothing from the ROM | yes |
| `python3 tools/check_publish.py` | before a commit: number lists in the staged files that also stand in the ROM; judge each | yes |
| `make check-core` | compares `tools/emu` with Mesen2; pictures: `tools/check_picture.py` | yes |
| `tools/twin.sh <frames> <seeds>`, `tools/pcwork.sh <frames> <seeds>` | whole games on the C alone; single frames of the PC program with pixels | yes |
| `tools/see.sh <seed> <frame>` | register writes of ROM and C next to each other | yes |
| `python3 tools/uncovered.py` | instructions of the ROM that never ran in a comparison | yes |
| `python3 tools/ls.py <bank>:<from> <to>` | compact listing for reading | yes |

## Status
Update it in the same step as the work. "Passes" needs a date and the command that was run.

| phase | state | evidence: command and its last line | date |
|---|---|---|---|
| 1 identified, tools | passes | `docs/ROM.md`; tools built and in use | 2026-12-23 |
| 2 coverage log | partly | `tools/cover.py`, 36 seeds x 20000 frames: 24678 code bytes. Multiball, bonus stages, extra ball hardly seen | 2026-12-23 |
| 3 ROM rebuilt | passes | `make`: `build/game.nes: OK` | 2026-12-23 |
| 4 graphics and data | open | read from the ROM at run time; no files made of them | |
| 5 names and documents | partly | all systems in `docs/how-it-works.md`; many addresses have no name in `cfg/` yet | 2026-12-24 |
| 6 C, area by area; the ball | passes | `make test`: `test: PASS`; `make spoil`: 46 of 46 noticed | 2026-12-24 |
| 7 way to the PC program chosen | passes | `docs/DECISIONS.md` 6 | 2026-12-24 |
| 8 runtime | passes | `make pc`; `pc/console.c` | 2026-12-24 |
| 9 lockstep | passes frame by frame from the ROM's state, and as a free run for short games; of 16 longer ones 9 have no difference, the others part at a bonus stage or by a sound tick (`docs/pc.md`) | `tools/pcwork.sh` in `make test`; `make free`: `free: PASS` | 2026-12-24 |
| 10 sound | partly | register writes equal (twin); the sound itself never compared or listened to | 2026-12-24 |
| 11 front end | partly | window, keys, controller code; tried only with SDL's dummy drivers | 2026-12-24 |
| 12 states and rewind, 13 Enhanced, 14 asset files | open | | |
| 15 packages, 16 published | open | | |

## Where knowledge goes

| what | where |
|---|---|
| the cartridge | `docs/ROM.md` |
| how one part of the game works | `docs/<area>.md` |
| names of code and memory | `cfg/labels.d/<area>.txt`, `cfg/ram.d/<area>.txt` |
| at which address each PRG bank runs | `cfg/banks.txt` |
| who owns which files, interfaces | `docs/PORT.md` |
| how to use it for another NES pinball game; snippets are checked by `python3 tools/check_wiki.py` | `docs/wiki/` |
| the PC program, its known differences | `docs/pc.md` |
| what each routine was compared with | `docs/coverage.md` (made by a tool) |
| what is left to do | `TODO.md` |
| decisions and why | `docs/DECISIONS.md` |
| a trap that cost time | `docs/TRAPS.md`: symptom, cause, what to do |
| what an interrupted agent was doing | `build/handoff/<name>.md` (not in git) |

This file stays short: rules, commands, status, pointers. Details belong into `docs/`.
