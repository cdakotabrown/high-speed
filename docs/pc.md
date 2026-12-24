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
- `c/game.h` has three functions to the outside: `hw_read`, `hw_write`, `hw_spend`. Each lets some time pass.
- `pc/console.c` draws the picture along with that time and calls the game's interrupt routines when the picture gets there. The game runs in a coroutine, so an interrupt can come in the middle of it, as in the original.
- `pc/apu.c` makes the sound from the writes to the sound unit.
- `pc/main.c`: window, sound output, keys.

## Compared with the original
`tools/pcwork.sh`, part of `make test`: each frame starts from the ROM's state and is done by both; memory, picture unit and all pixels are compared. 20 games of up to 9000 frames: no frame with other memory, none with another picture but these, which are counted apart:
1. The sign before the title changes tile banks within line 115, some dots earlier or later: up to 40 pixels of that line.
2. The first picture after a bonus stage.
3. Pictures of a ball whose tiles the ROM takes from its own stack.

## Known differences
- **Calculating costs no time.** Only accesses to the hardware and marked places (`hw_spend`) do. Loading a screen can take a frame more or less than on the console, and from then on a free run is shifted by that frame. The rules, and the ball, are not touched: they count frames.
- **The sound was not compared with anything.** Which values go to the sound unit, and in which frame, is the same as in the original (twin). How they are turned into sound was written from general knowledge and has not been compared with a recording or heard by anybody.
- The NES's colours are a palette chosen here; televisions differed.
- Saved states, rewind, settings, packages for other systems: not made. High scores are lost at the end, as on the cartridge, which has no battery.
