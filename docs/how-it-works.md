# How High Speed works
Addresses are `bank:address`; the names are ours. Everything here is in the C files named beside it and was compared with the ROM (see "Checked by"), unless it says *probably*.
Read the C in this order: `frame.c`, `balls.c`, `walk.c`, `walls.c`, `math.c`, `flippers.c`, `rails.c`, `rules.c`, `lamps.c`; then `objects.c`, `stages.c`, `screens.c`, `display.c`, `sprites.c`, `screen.c`, `pictures.c`, `sound.c`.
How the PC program is made: [pc.md](pc.md).

## One frame (`c/frame.c`, 1:D35D)
The main program is an endless loop. The whole game runs inside the vertical-blank interrupt, once per picture (60 times a second). `GameState` ($04) picks a routine from a table at 1:CFED; state 0 is play:
1. what the last frame prepared goes to the picture unit (E:8704)
2. music choice, buttons, nudging and tilt
3. **all balls move**, then the flippers, then the sound player and the plunger
4. odd frames: lamps, end of ball, messages, objects. Even frames: serving the next ball
5. the frame's points are added to the score, sprites are listed, speech or pause if wanted

## The ball (`c/balls.c`, `c/walk.c`, `c/math.c`)
Up to three balls, one array for each property. Position and velocity have 8 bits of fraction: 1/256 pixel.
- **Gravity** is 9/256 pixel per frame, every frame. The limits are 4 pixels per frame sideways and 5 up or down. There is code for sideways friction, but its constant is 0.
- A ball has **two descriptions of its movement**: x and y speed to move with, angle (256 steps) and speed (1/32 pixel per frame) to bounce with. Tables of sines, arctangents and squares convert between them.
- **Collision is a bitmap.** The table is a map of 8x8 tiles, one bit per pixel. The ball is a single point that is walked pixel by pixel until its way is over or it meets a set bit; so no speed carries it through a wall.
- It then goes back to the last free pixel. The tile and the quarter of it that was hit give one of 96 **wall types**.
- When several balls hit something in the same frame, one bounces and the others are put back to where they began the frame.
- Every other frame two balls closer than 10 pixels fly apart along the line between them, each a little faster.
- A ball that stands still for 50 frames is thrown out in a random diagonal.

## Walls (`c/walls.c`)
Most types are a slope: `new angle = constant - old angle`, and the wall takes away a fixed amount of speed (0, 1/2 or 2 pixels per frame). The others add something: bumpers (+1 pixel per frame, the angle off by a random few steps, 500 points),
slingshots, ramp mouths, tips of the inlanes, the kickback.

## Flippers (`c/flippers.c`, 5:C37A)
There is no physics in them. A flipper has 6 frames and moves 2 per frame; for each of three positions there is a table with its height at every pixel. If that line passes the ball while it moves, the ball is **set** on the line and gets
a speed from a table that is indexed by nothing but its place on the flipper. How fast the ball came does not matter.

## Ramps, plunger lane, locks (`c/rails.c`, 0:B5BA)
None of these are simulated either. The ball becomes a bead on a string: one of 14 lists of points, a place in it, a speed along it, and a constant slope. The end of each list has its own routine: back to the table, into a lock, and so on.

## Rules (`c/rules.c`)
`Phase` ($AC) is the story: 0 green, 1 yellow, 2 red lights to hit; 3 all lit, run the light; 4 the chase; 5-6 balls get locked; 7-8 multiball with the jackpot open; 9-10 multiball, jackpot taken.

| for | points |
|---|---|
| slingshot / bumper | 10 / 500 |
| spinner, half a turn | 100; 1,000 after three ramps |
| target that is not wanted / wanted light / lit gear | 1,000 / 10,000 / 20,000 |
| ramps in a row | 25,000, 50,000, 75,000, 100,000 ... |
| running the red light | 50,000 to 250,000, by gear |
| jackpot | starts at 250,000, grows with every point of the multiball, at most 2,000,000 |

The score sticks at 99,999,990. The speed on the dial ends at 69. An inlane loads the kickback again, once; after that the lit gear target has to be hit before an inlane does it again.
Seven pushes of one kind within a second cost a warning; the tilt comes when the warnings are used up.

## Lamps (`c/lamps.c`)
The rules only keep numbers. Every other frame they are turned into 18 bytes with a bit for each lamp; lit lamps are sprites. Half of the 132 are drawn in each frame, in changing order, because the NES shows only 8 sprites in a line.

## Things on the table (`c/objects.c`, 2:AF6E)
There are four places for things. Places 0 to 2 are filled in turn, place 3 is for the prize and for what brings back a lost flipper. A thing is a number, `Kind`; each number has its own routine, and a thing that begins
to behave differently simply gets another number. What the C shows them doing:

| kinds | what they do |
|---|---|
| 1 | brings a new flipper |
| 2-4 left, 5-7 right | fall down an inlane, wait, and take the flipper with them |
| 8 / 9 / A | carries a ball that lands on it / slows balls / holds a ball for 96 frames and lets it go another way |
| B, C | run after the ball and hit it; hit hard enough they fly off the table |
| D-F | walks to a flipper and lays something on it that goes off after 96 frames |
| 12, 13 | the gate of a ramp |
| 14 | the prize: points (more each time), clearing the table, or an extra ball |
| 17 | picks up a ball in the middle and drains it; more than 9 pushes within a second shake it off |
| 18-27, 2B, 33-38 | the ways into the bonus stages and out again |
| 2C-2F | the wheel with the prize that was won |
| 30-32 | a foot kicks a ball that has been lying at the plunger for too long |

Only one new thing starts per frame, and only when its part of the table's picture has been copied into picture memory.

## Bonus stages (`c/stages.c`)
Two kinds, and a prize after them. In the **gallery** the player shoots at up to 31 figures, twelve balls at a time. The figure that is hit is looked up in a map of 16 x 8 fields. In the **race** four cars drive round one of six tracks; the player hits up
to three balls into them. A car steers for its next goal; the angle comes from tables of logarithms. When the time is over, hits or energy are counted into points.

## Everything around the table (`c/screens.c`, `c/screen.c`, `c/pictures.c`)
Title, text pages, menu, bonus count, results of several players, best ten with names, pause. Each is a number of `GameState`, with one routine for each step.
- The table scrolls and the display stands still, because the cartridge counts picture lines and interrupts: the interrupt changes tile banks and the place that is drawn from.
- The bent title is the same trick in each of up to 128 lines.
- In play a tile of the table is replaced every second frame, so the table changes without a pause.
- The rolling ball is drawn in software: what lies above it is cut out of its picture, and the result is sent as new tiles, one ball per frame (`c/sprites.c`).

## Sound (`c/sound.c`)
Four channels. Each has a melody and, in front of it, an effect; both are lists of bytes: notes, lengths and 25 commands (loops, slides, vibrato, swell, tempo). Speech has 4 bits per sample, one value put in between, and goes
straight to the output level; the whole game stands still while somebody speaks.

## Bugs of the original (all kept)
| what | where |
|---|---|
| **Slingshots** look up their strength with the address of a text line instead of the ball's height ($79 for $78). They read past the table: program code becomes the ball's speed | 1:C206 |
| **Several balls**: if one hits the lit gear target while another hits something, the loop loses count. A ball can bounce twice, or a ball number of 3-6 overwrites position and direction of another | E:94E8 |
| **Kickback**: a subroutine leaves with a jump. The camera moves twice in that frame and a zero lands in the sound player's memory | E:9640 |
| Right kickback starts at step 2 of its path, not 0 | 0:BE9F |
| Two balls collide: camera and ball pictures stand still for a frame | 1:DAF5 |
| Some slopes reflect a small range of angles by 1 or 5 steps too much or the wrong way | `slopes[]` in walls.c |
| A ball that rolls backwards on a downhill path would be shot forward at full speed (sign ignored); not seen in play | 0:B5BA |
| The kickback's plunger is not drawn in every fourth frame | 1:D5B7 |
| Two colours of the game-over screen depend on what the last frame of play left in scratch memory | 0:AF39 |
| Sound effect $1C has its list at $0066, in the game's own memory. In the bonus count that is meant; elsewhere it plays whatever lies there | 6:ACF7 |
| The display writes the held ball's timer into the text's memory ($0603) | `DrawDisplay` |
| "In front of the balls or behind them?" looks at the ball with the number of the thing | 2:B904 |
| Gallery: above a figure's middle the direction of the bounce is not stored; what scratch byte $2C held is used | 4:BD76 |
| Race: while a car's way to its goal is calculated, the fractions of x and y are exchanged | 5:D39C |
| The rocket's picture 6 takes its view from the thing in place 1, whichever place the rocket has | C:A071 |
| Lightning takes bytes of the program as chance; the second one is read at a place that depends on the picture just drawn, probably not meant | 8:ADC5 |
| The giving back of a ball leaves a ball number where the thing's number is expected (stage 4) | 2:B782 |
| Speech that begins with a pause slides from the last value of the speech before | E:8AE4 |
| Best ten: colours of unused rows are what other routines left in $34-$37 | `SendRanks` |
| A ball picture's tile number passes on a carry when the tile is $FF | C:B120 |
| Frames whose work takes too long are dropped by the next interrupt, in the menu and the title | F:FF4F |

## Never used
Wall type $27, a table with a wall for each pixel: no row of the collision map has a tile that leads to it.

## Checked by
`make test` (last line `test: PASS`), details in `docs/coverage.md`:
- **calls**: when the game enters one of the listed routines, the ROM's code and the C both run from the same state, and all memory they leave is compared. The same with altered states, to reach what random play does not.
- **hybrid**: the game is played with every frame of play computed by the C, next to the same game on the ROM.
- **twin**: whole games of 24000 frames on the C alone, from power on, next to the ROM: memory, picture unit and every write to the sound unit. 52 games with different input; in the ones numbered from 100 on, rare things are forced to happen.
- **PC frames**: single frames of the PC program, pixel by pixel, see [pc.md](pc.md).
- `make spoil`: 46 planted mistakes, one at a time; each must be noticed.
- The emulator that runs the ROM is our own (`tools/emu`). `make check-core` compares its memory with Mesen2, `tools/check_picture.py` its pictures.

What this does not show: 187 of the 22137 instructions of the disassembly never ran in a comparison (`python3 tools/uncovered.py` lists them; 33 of these are a table that the disassembler took for code). Two of the forced games ended early because
the *original* crashed in a state that a real game does not have. Times are only near the console's.

## Open
- What 1:D675 (bits $30 of `Saves`, a direction with B held) sets off.
- What the pictures of the things show was not looked at for all of them; the table above says what the code does.
- Names of places (jail, freeway) are guesses from the messages and the real machine.
