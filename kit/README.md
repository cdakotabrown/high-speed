# The kit this project was started from
Written before the work began, for whoever starts such a project with Claude Code. What came of it is in the [README](../README.md).

Markdown files that let Claude Code take the NES pinball game **High Speed** apart and rebuild it: first a disassembly that gives the ROM back byte for byte, then
documents and readable C that explain how the game works, then a native PC program, compared with the original frame by frame.

**What this method has behind it: two finished Super Nintendo games. On the NES it is untested.** The way of working, the checks and the tools around the emulator carry over; everything
about the NES itself comes from general knowledge and must be confirmed on the way. The files say which is which.

## Before you start
- **Your own ROM** of the game, a `.nes` file. It stays on your computer; nothing here looks for or downloads one.
- **Linux, or Windows with WSL.** The tools were used on Ubuntu under WSL only.
- `git`, `gcc`, `make`, `python3` with `venv`, `curl`. Later also SDL2 (`libsdl2-dev`).
- Room on the disk: several gigabytes. Internet access on the first day, for the emulator (Mesen2) and the assembler (cc65).

## Start
1. **Put your ROM into the folder `baserom/`** here. The file name does not matter. Nobody changes, moves or renames your file; a copy is used.
2. Open Claude Code in this folder and type:

> start

Claude first reads the ROM's header and tells you which cartridge it is, whether that fits the plan, and what will need new work. **Read that answer before you go on.**

## Letting many agents work
Claude does not start a big group of agents unless you ask for it in your own words. If you want that, type something like:

> Use a swarm of agents for this project, up to 6 at the same time. Split the work as kit/swarm.md says, and check their results yourself.

The number is yours. More agents use more of your plan's limits and more of the computer. An NES game is small: more than a handful will get in each other's way. They are useful after the ROM is rebuilt and the
main loop is documented, not before.

Between milestones, `go on` is enough; `status?` gets you the status table in plain words. If a session ends in the middle, open Claude Code here again and type `go on`: the state is in files.
Look at the window now and then. An agent that waits for your permission stands still and cannot tell anybody.

## What you will have, step by step

| milestone | what is in your hands |
|---|---|
| ROM identified | a page that says what the cartridge is and what the method can do for it |
| ROM rebuilt | `make` turns source files into exactly your ROM. Proves the disassembly complete, not that anybody understands it |
| Game mapped | documents: main loop, ball, flippers, table, scoring, scrolling, sound, with names and addresses. **For exploring how the game works, this is already the goal** |
| Readable C | the same rules as C, each routine compared with the ROM's own code |
| It runs | a program without a window that plays the game and is compared with the original in the emulator |
| It is playable | a window, sound, controllers, menu, saved states, rewind |
| It is more than the original | an Enhanced style, assets as ordinary files, mods: whatever you choose |
| It can be passed on | packages for Windows and Linux, without anything of the game in them |

You can stop after any of these and still have something complete.

## Decisions that are yours
Claude asks when one of them comes up, with a recommendation:
- **Which systems interest you.** Ball physics, table logic, picture tricks, music? They are taken first.
- **How far to go**: documents only, readable C, or a PC program.
- **Which way to the PC program**: C written by hand, or C translated by machine. [kit/3-pc-program.md](3-pc-program.md) compares them.
- **What Enhanced may change.** The advice for a pinball game: never the ball.
- **How it looks, sounds and feels.** No test can judge that. In the earlier projects two "improvements" passed every test and were taken out again after the owner had played.
- **Every commit, push and publication**, the licence, and under which name.

## What it cannot promise
- "Identical" means identical in everything that was compared, against an emulator. The files make Claude list what was not.
- Reverse engineering for study is judged differently from country to country, and so is passing on the result. Nobody here has given you legal advice. The rules keep the ROM and everything extracted from it out
  of git and out of the packages; more is not promised.
