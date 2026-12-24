# Traps
## The disassembly makes sense in one half of the banks only
Cause: PRG mode 0 assumed; this game uses mode 1 (bank 14 at `$8000`, the switched pair at `$A000`/`$C000`).
Do: read the mode from the running game.
## Mesen2 prints nothing in test mode
Cause: relative paths. Do: absolute paths, and `HOME=build/mesenhome`, so that the user's own settings stay untouched.
## A loop seems to count wrongly after a call
Cause: many routines give back another X than they got; the original has bugs from this itself.
Do: compare all three registers' use after each `jsr` when converting. The referee finds it only in states where it matters, e.g. two balls in one frame.
## A branch after `stx` / `sta`
Stores set no flags on the 6502: the branch still sees the comparison before (1:D5B7).
## The hybrid run differs although no call was wrong
Causes so far: an interrupt fell into a routine that takes no time in C; scratch bytes scrambled that the routine never writes in the ROM.
## A planted mistake is "noticed", but by a failure the good C has too
Do: run the same checks on the good C first. `tools/spoil.sh` does so and stops if one fails.
## Screenshots from Mesen2 do not fit the frame
They are one frame behind (`tools/check_picture.py`, `--back 1`).
## The PC program hangs in the menu
Cause: the interrupt mask. While the main loop idles it stays as the last frame left it; line interrupts must not be let through there.
## A frame seems to be done twice, or its end is missing
Cause: on overrun the next blank interrupt resets the stack; the rest of the frame is lost. The C must drop it too, not finish it.
## `make check-core` differs in a few frames
Cause: the sample falls into the middle of a frame's logic, where a few instructions more or less are done. The tool counts those apart. Speech before the game also differs by the place of the sample.
## A table of the ROM had got into the tests
Cause: it was typed in as a list of numbers, for convenience; no file name gives that away. Tests read tables with `rom8()` as the C does. Run `python3 tools/check_publish.py` before a commit.
## It builds here and not from a fresh checkout
Cause: `build/base.nes` had been copied by hand. `make disasm` makes it now. Try `git checkout-index -a --prefix=<empty folder>/` before publishing.
## A screen that is loading plays its music too fast, or the sign counts three frames in one
Cause: every call into another bank writes `$2000` twice, blank interrupt off and on. Switched on while the blank flag is still set, it comes again. Not a fault of the emulator: keep it (`Far` in `c/game.h`).
## A split is some pixels off although the cycles are counted
Cause: a register is reached in the last cycle of the instruction, not at its start, and the picture unit has drawn 3 dots per cycle meanwhile (`ppu_to_access` in `tools/emu/nes.c`, `access_begins` in `pc/console.c`). Against Mesen2 the sign's line 115 differed in 20 of 42 pictures before that, in 3 after.
## Two runs agree for seconds and then the sound is one tick apart
Cause: a screen that is loaded without waiting for the blank (the count after a ball). How many ticks fall into it depends on when in the frame the loading began. `REG=4004 REGALL=1 tools/free.sh <frames> <seed>` shows the ticks of both sides.
## A check passes, and most of it was the menu
Cause: the player presses START once; after its only game the run idles. Equal numbers for different seeds were the hint. Count what a run did (`tools/free.sh` prints frames of play, games, phases).
## A planted mistake is "noticed" on a busy machine
Cause: `timeout` ends the run with 124, and that is not 0 either. `tools/spoil.sh` tells the two apart now.
