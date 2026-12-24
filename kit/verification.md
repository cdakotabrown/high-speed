# What a check proves, and what it does not

No single check is enough. Each covers a hole of the others.

| check | compares | proves | does not prove |
|---|---|---|---|
| byte match | rebuilt ROM with the ROM | every byte is accounted for; the source is complete | that anything is understood. `.incbin` matches, too |
| function test on captures | C with registers, all RAM and the bank registers of a real call | the routine is right in situations that really happen | rare branches; anything never captured |
| fuzzing against ROM code | C with the ROM's own routine in an interpreter, on invented memory | rare branches, edges, unused classes | anything the interpreter gets wrong; the order of calls; that a state is possible |
| lockstep | the whole program with the game in the emulator, every logic frame | routines work together, in the right order, over long play | what the scenarios do not reach; what is excluded; timing, unless the beam is compared |
| pictures | pixels of chosen frames | the renderer; uploads | frames in between; how it looks on a display |
| sound | writes to `$4000-$4017`; samples | the music player; the sound chip | that it sounds right on a real device |
| states | an uninterrupted run with one that was saved and loaded | nothing is forgotten in a state | that the uninterrupted run is right |
| person | what they see, hear and feel | what no test can | anything they did not try |

The emulator is the reference for everything after the byte match. It is not a console: where Mesen2 is wrong, all this is wrong with it. Neither of the two SNES projects behind this method was compared with real hardware, and nothing on the NES has been done with it yet.

## Function tests
- Capture registers, all 2 KiB of RAM, work RAM if there is any, and the mapper's registers at entry and at the return with the same stack pointer. Drop samples that an NMI or IRQ interrupted.
- Hook the routine by its offset in the PRG ROM, not by CPU address: many banks run at the same one.
- Run the C on the entry state. Compare **all** of RAM except the stack and named scratch bytes, and the registers the callers use, flags included. The carry flag is often a result.
- Results: PASS, FAIL, NODATA. Print how many samples and how many of them changed anything. Twelve samples of "nothing to do" prove nothing.
- Each sample in a process of its own with a time limit, so that a crash or an endless loop is one failure, not the end.

## Fuzzing against the interpreter
- The interpreter is a 6502 without decimal mode, with unofficial opcodes, the PRG banks and logged register writes; no timing, no picture. It does not exist yet. Test **it** first: with a public CPU test, then with captures. ROM code in the interpreter must give what the game gave.
- Start from captured states and change values the routine *reads*. A state that makes the ROM run instructions not seen before becomes a new start. That reaches rare branches step by step.
- Count calls that were skipped (unknown instruction, no return). If they are not counted, a routine looks tested and is not.
- A difference has three possible causes: the C, the test, or a state the game cannot produce. The third needs a reason written beside the exclusion.
- If the original hangs or destroys memory on a state, write down which, and what the C does instead.

## The ball
A pinball game punishes the smallest fault: one bit in the ball's position, or one frame in a flipper's press, and all that follows is another game. This is advice; nobody has looked at this game's code yet.
- Compare position (with its fraction), speed and random state after **every** frame, in function tests and in lockstep.
- Look only at the **first** difference. Later ones are its children.
- Fuzz movement and collision by area: every pixel of the table, a grid of speeds, all flipper positions, C against the ROM's own code.
- "Looks the same" and "ends with nearly the same score" are failures.
- A recorded whole game that ends with the same score, frame for frame, is worth more than many short runs. Keep several, with every target of the table hit in at least one.

## Lockstep
- Feed the program **what the game got**: the pad values at each read, in order, and other answers from outside if logic depends on them (`$2002`, `$4015`, open bus). Not the buttons by time. If the game reads the pad twice because of DMC, log the value it settles on.
- Compare all 2 KiB of RAM after every logic frame, the rest (nametables, CHR RAM, palette, OAM, work RAM, bank registers) every few frames.
- **Exclusions** are the weak spot. Allowed: stacks, counters of real time, scratch. Evidence for each, by one of these:
  - *scramble test*: write random values there after each pad read **in the original**. If its log stays the same, nothing depends on them. This test once showed that one byte of a block believed to be scratch was real.
  - *live test*: list bytes that are read in a frame before they are written.
- Three seeds at least. Scripts for every stage, every bonus round, menus, tilt, losing the last ball, more than one player. A scenario must print where it got to, and fail if it did not arrive.
- If the original freezes, the program in parity mode must freeze in the same frame.
- After a change in the program only its side has to run again; keep the emulator's logs, tied to scenario, seed, length and probe version.

## Pictures
- Compare every pixel, all 256x240. Compare colour *numbers* where you can: which RGB value a number has is a matter of the palette file, not of the game.
- The original draws while it computes; a program without lag draws a finished picture. If a picture differs, compare it with the program's picture *before* the next logic frame; if that fits, it was late. Anything
  else is a fault.
- A picture that shows more of the table than the original: the original's part must be equal; the rest must equal what the original shows when it has scrolled there.

## Sound
- Level 1: each write to `$4000-$4017`, in order, frame by frame. This can be exact, and must be. There is no second processor whose memory would have to be compared.
- Level 2: the samples of your sound chip against one reference; say which, and how close. Against another emulator this was not exact in our SNES projects.

## Is the check itself awake?
- **Spoil something on purpose** and see it fail: a constant in the C, a picture shifted by a pixel, a sprite missing. Do it for each new check.
- Look at the numbers: comparisons made, routines covered, frames reached. A run that ended early also shows no differences.
- Measure coverage by instruction: which ones of the ROM ran *inside a comparison that passed* (`tools/coverage.py`). List the rest with reasons.
- Run the checks on the tree as it is now. After an edit, old results are history.

## Words to use

| word | means |
|---|---|
| matching | byte for byte the same ROM |
| identical (in N frames, N seeds) | every compared byte was the same; say what was not compared |
| tested | a check that can fail ran and passed; name it |
| written | nobody has run it |
| probably | read in the code, not proven |

Do not say "perfect", "fully" or "100 %" about behaviour.
