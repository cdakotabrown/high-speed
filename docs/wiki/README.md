# How High Speed works, with snippets
What the NES game *High Speed* does, piece by piece, with its code. The full description, with addresses, is [how-it-works.md](../how-it-works.md); this is the shorter way in.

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
| [11 Testing](11-testing.md) | how do we know that the C is right? |
| [12 Mistakes](12-mistakes.md) | what went wrong in the original |

## The snippets
They come from the file named above them. This C was written after the ROM's code and compared with it. `ram[]` and names in capitals (`BallX`) are the console's memory, `rom8(bank, address)` reads a table in the player's ROM. A snippet can be the beginning or the middle of
a routine; the file has the rest. `python3 tools/check_wiki.py` checks that each one still stands, line for line, in the file it names.

Tables, pictures, music and texts of the game are not in this repository. They belong to its owners.

## Ten ideas that carry the game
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

## Some numbers
| | |
|---|---|
| gravity | 9/256 pixel per frame, every frame |
| fastest | 4 pixels sideways, 5 up or down per frame |
| size of a ball | 16 x 16 pixels, drawn from several tiles |
| table | two screens high |
| flipper | 3 positions, up in 3 frames |
| bumper | speed + 1 pixel per frame, angle off by 1 to 4 of 256 |
| a ball that stands still | is thrown out after 50 frames |
