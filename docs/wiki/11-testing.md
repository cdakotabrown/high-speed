# 11 Testing
A pinball game is a machine that goes on by itself for minutes. A tiny mistake at the beginning is another game at the end. You do not find such mistakes by playing.

## The same game twice
The C and the ROM's own code run next to each other, and **all** of the memory is compared, not only the ball:

| check | what it does |
|---|---|
| `c/tests/referee.c` | one call of a routine at a time, from states of real games and from altered ones |
| `c/tests/twin.c` | whole games of 24,000 frames, compared after every frame |
| `pc/test.c` | single frames of the PC program, with every pixel |
| `pc/free.c` (`make free`) | both from the power switch with the same buttons, and nothing is put right on the way |

`make test` runs the first three. The first frame that differs names the byte. The results are in [docs/coverage.md](../coverage.md), and what is known to differ is in [docs/pc.md](../pc.md).

## Are the tests awake?
A test that always says "fine" is worse than none. `make spoil` plants 46 mistakes, one at a time, and each must be noticed. It runs the good program first: once a mistake was "noticed" only because the good one failed the same test.

## What did the run do?
A player that presses at random plays badly, and never sees most of the game. Count what happened: frames of play, games, how far the rules got. A run that passes may have been the menu for most of its time.

## Make rare things happen
Multiball, a full lock, the last bonus: a random player does not get there in hours. The tests write into memory, "three balls are locked now", into both programs, and go on from there. If a state could not happen in a real game, a crash in it means nothing, so the forced
ones are marked (`c/tests/play.h`).
