# How to build a pinball game for the NES
What the NES game *High Speed* does, piece by piece, with its code, and what of it you can use for a game of your own.

| page | question |
|---|---|
| [1 The frame](01-frame.md) | what happens in which order, 60 times a second? |
| [2 The ball](02-ball.md) | how is it moved? position, speed, gravity, angles without floating point |
| [3 Walls](03-walls.md) | how does it hit something, and where does it go then? |
| [4 Flippers](04-flippers.md) | why there is no physics in them |
| [5 Paths](05-paths.md) | ramps, plunger lane, locks, kickbacks |
| [6 Rules](06-rules.md) | score, modes, lamps, messages, tilt |
| [7 Several balls](07-multiball.md) | multiball and what it costs |
| [8 The screen](08-screen.md) | a table higher than the screen, a display that stands still, pictures that change |
| [9 Sprites](09-sprites.md) | 8 per line, lamps, a rolling ball, things on the table |
| [10 Sound](10-sound.md) | music, effects over it, speech |
| [11 Testing](11-testing.md) | how to know that it is right |
| [12 Mistakes](12-mistakes.md) | what went wrong in the original, and how you avoid it |
| [**The starter table**](starter.md) | a small pinball game for the NES that works, in ca65, to begin with |

## Two kinds of snippets
- **From the original**, with a path like `c/walk.c` above them. This C was written after the ROM's code and compared with it. It is C so that one can read it; `ram[]` and names in capitals (`BallX`) are the console's memory, `rom8(bank, address)` reads a
  table in the cartridge.
- **From the starter**, with a path like `docs/wiki/example/src/ball.s`. New 6502 code, written for this wiki, that uses the same ideas in a simpler form.

A snippet can be the beginning or the middle of a routine; the file has the rest. `python3 tools/check_wiki.py` checks that each one still stands, line for line, in the file it names.

## What you can take
Take the ideas and the starter. **Do not take the original's data**: tables, table layout, pictures, music and texts belong to its owners, and they are not in this repository either. The files in `c/` retell a commercial program line by line, so do not paste them
into a game you want to release; the starter has nothing from the cartridge in it. (This is caution, not legal advice.)

## The ten ideas that matter most
1. The ball is a **point**. Its size is put into the walls.
2. Collision is a **bitmap**, not geometry, and the ball is walked **pixel by pixel**.
3. A wall is a **type** looked up in a table: a direction plus what is special about it.
4. Speed is kept as x and y to move with, and turned into **angle and speed** only to bounce.
5. A flipper is a **table of heights**, and the shot depends only on where on it the ball was.
6. Everything that is not open table is a **path**: a list of points and one number for the place on it.
7. Rules only change **numbers**; lamps, display and sound look at those numbers later.
8. The game's story is **one number**, `Phase`.
9. All that is random is there to **break loops**: bumpers, stuck balls, posts.
10. Pictures are prepared in memory during the frame and only **copied** in the blank.

## Numbers to start from
| | original | starter |
|---|---|---|
| gravity | 9/256 pixel per frame, every frame | the same |
| fastest | 4 pixels sideways, 5 up or down per frame | 4.7 after a bounce, 4.9 from a flipper, 4.5 falling |
| size of a ball | 16 x 16 pixels, drawn from several tiles | 8 x 8, one sprite |
| table | two screens high | one screen |
| flipper | 3 positions, up in 3 frames | 3 positions, up in 2 frames |
| bumper | speed + 1 pixel per frame, angle off by 1 to 4 of 256 | + 1.25, angle off by up to 8 |
| wall takes | 0, 1/2 or 2 pixels per frame, by its type | 1/4, 1/8 or nothing, by the angle |
| slowest thing you must handle | a ball that stands still for 50 frames | 60 frames |
