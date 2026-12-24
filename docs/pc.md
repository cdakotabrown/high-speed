# The PC program
`make pc` builds it, `build/high-speed` starts it (it takes the first `.nes` in `baserom/`; another file can be named). It needs SDL2 and the player's own ROM, whose SHA-1 it checks: pictures, sounds and tables are read from there. **No code of the ROM
is run.** The game is the C in `c/`; `pc/` is what the console was.

| key | button | in the game |
|---|---|---|
| left Shift, Z, arrow left | left | left flipper |
| right Shift, /, X, Space | A | right flipper, plunger |
| C / V | B / SELECT | pushes the table |
| Enter | START | start, pause |
| arrows | cross | menu |
| F11 / Esc | | full screen / quit |

Controllers that SDL knows should work too; none was tried.
Without a window: `build/high-speed --frames N --press frame:buttons,... --wav out.wav --picture N:out.ppm`. The numbers after `--press` are bits: 1 A, 2 B, 4 SELECT, 8 START, 16 up, 32 down, 64 left, 128 right. The same input gives the same hash.

## How it is put together
- `c/game.h` has three functions to the outside: `hw_read`, `hw_write`, `hw_spend`. Each lets some time pass: an access 4 cycles (the register is reached in the last of them, as on the console), `hw_spend(n)` the n cycles that the original's instructions take at that place. `hw_spend(-3)` (`Jumped`) takes back what a jump saves against a call. Two more: `hw_waiting()` marks a loop that waits for an interrupt, `hw_idle()` is the original's "wait here until the line interrupt came".
- Calls into another program bank (`Far`, `FarIn`, `FarOut`, `DataBank` in `c/game.h`) switch the blank interrupt off and on, as the original does. If the blank has begun and nobody has read `$2002`, switching it on is one more interrupt: a screen that is being loaded gets several sound ticks per blank that way. The C has no banks, but keeps this.
- `pc/console.c` draws the picture along with that time and calls the game's interrupt routines when the picture gets there. The game runs in a coroutine, so an interrupt can come in the middle of it, as in the original.
- `pc/apu.c` makes the sound from the writes to the sound unit.
- `pc/main.c`: window, sound output, keys.

## Compared with the original
Two checks, and they answer different questions.

`tools/pcwork.sh`, part of `make test`: each frame starts from the ROM's state and is done by both; memory, picture unit and all pixels are compared. 20 games of up to 9000 frames: no frame with other memory, none with another picture but these, which are counted apart:
1. The first picture after a bonus stage (2 frames in each of 4 games).
2. Pictures of a ball whose tiles the ROM takes from its own stack.

`make free` (`pc/free.c`, `tools/free.sh <frames> <seeds>`): the PC program and the ROM are switched on once and get the same buttons in the same frames. Nothing is put right on the way and the C gets nothing from the ROM's side. At line 241 of each frame, when both have finished their frame: all memory, the picture unit's memory and every pixel. It prints the first difference, each shift of a change of state, and how many frames and pictures differ.
Results (2026-12-24, nothing forced into memory):
- Seeds 1, 9, 17 ... 97: a player that presses at random. It plays **one short game**, 50 to 85 seconds, never gets past the second light, and then stands in the menu. 13 seeds, up to 40000 frames: no frame with other memory, no other picture, no shift.
- Seeds from 1000: a player that aims at the ball and starts again when a game is over. 1001 to 1016, 20000 frames each, 12700 to 17500 of them play, one or two games: **9 of 16 without any difference** (1002, 1003, 1005, 1007, 1008, 1010, 1013, 1015, 1016). Four part where a **bonus stage is loaded** (1001, 1004, 1006, 1009). Three
  begin with one tick of the sound player more or less, on the count screen (1012, 1014) or the best ten (1011); in 1011 and 1014 that is over after 130 to 370 frames and no picture differs, 1012 shifts later.
- Multiball was not reached in any of them.

Before the times were counted the first difference was at frame 14 and the games were up to 10 frames apart.
Left out there, with the reason:
- the bytes that the other tests leave out as well (scratch, the stack: `pc/test.c`);
- on the best ten, the colours of rows that no entry of this game uses (`$395`, `$396`, `$39D`, `$39E` and their four places in the picture unit, until the next screen has sent its colours): the original takes them from `$34`-`$37`, where the sound player and others leave what they counted with. The twin leaves them out for the same reason. They are counted (300 to 700 a game);
- frames in which both sides are in the middle of loading (about 470 a game): there is nothing finished to compare. That loading ends in the same frame is seen by the frames after it.

What is counted to the cycle (`python3 tools/cyc.py <bank>:<from> <to>` prints the cycles of a piece of the listing; `WORK=1`, `SUM=1`, `PROF=` of `tools/free.sh` show where the two sides differ): the start, the text pages, the sign with its speech, title, menu, the screens before a ball, loading the table, the count screens' loading, game over, entering scores and the best ten, the sound player, the text printer, the line interrupts.

## Known differences
- **Play's own arithmetic costs no time.** The ball, the flippers, the things on the table: none of it is counted, a frame of play takes 10,000 to 24,000 cycles less than on the console. That changes nothing as long as play only has to be done before the next frame, and the original never drops a frame in play either. Where play hands over to something that is timed, one number stands in for the time used so far (`c/frame.c`, `PLAY_SO_FAR`, `PLAY_BEFORE_COUNT`): estimates from measuring the original, not counts.
  - Speech that begins in play can end a frame earlier or later than on the console (seen once in 13 phrases).
  - When START opens the pause menu, one line interrupt more or less may have been served: byte `$4E` then differs until play goes on.
  - The count screen is loaded without waiting for a blank, so its sound ticks depend on the estimate. It fitted 18 of 18 balls of the random player, but not all of the player that aims (seeds 1012, 1014), nor when a test ends the ball by force.
- **Not counted yet, so a free run can still shift there:** entering a name, the results of several players, the pause menu, the bonus stages (one of them drops frames in the original, state `$2A`: the PC program does not), the frames of the count screens. At the start of a ball the lamps are taken as 750 cycles (711 to 790 were seen).
- After the original has dropped a frame (title and menu do), its work begins some cycles into an instruction; here it begins at once. Single pieces of work in the menu differ by 6 cycles for that. No frame or picture differed.
- **The sound was not compared with anything.** Which values go to the sound unit, and in which frame, is the same as in the original (twin). How they are turned into sound was written from general knowledge and has not been compared with a recording or heard by anybody.
- The NES's colours are a palette chosen here; televisions differed.
- Saved states, rewind, settings, packages for other systems: not made. High scores are lost at the end, as on the cartridge, which has no battery.
