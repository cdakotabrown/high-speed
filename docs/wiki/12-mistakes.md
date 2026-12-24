# 12 Mistakes of the original
It was a finished, sold product, and it has mistakes. They are kept in this project, and each teaches something. The full list with addresses is in [how-it-works.md](../how-it-works.md).

| what happened | what it teaches |
|---|---|
| **Slingshots read the wrong address**: `$79` instead of `$78`, one digit. Their strength comes from bytes of program code | Name your memory. `lda BallHeight` cannot be off by one. The slingshots work somehow, so nobody noticed |
| **A subroutine is called with JSR and left with JMP.** Its return address stays on the stack; the end of the next routine returns into its own middle, and the camera moves twice | Never jump out of a subroutine. If you must leave two levels at once, do it in one marked place |
| **A loop counter in X is destroyed** by a routine that is called inside the loop, but only if the lit target was hit while there were several balls | Write at each routine which registers it keeps. The starter's rule: `math.s` never touches X |
| **A comparison without its sign**: a ball that rolls backwards down a path would be shot forward at full speed | Try each speed in both directions |
| **A branch after a store**: `stx` sets no flags, so the branch still sees the comparison before. A picture is missing in every fourth frame | The flags are those of the last instruction that sets them. Also: shifts change the carry |
| **A bounce that turns a few angles the wrong way**, in some of 19 slopes that were written by hand | Let a program calculate it, and test all 256 angles |
| **Scratch memory that is still in use**: colours on the game over screen depend on what the frame before left there | Decide which bytes are scratch, and that nobody keeps anything in them over a call |
| **A frame that takes too long loses its end**, because the game runs in the interrupt | Main loop, and a flag ([page 1](01-frame.md)) |

Most of these share a cause: something that depends on another place in the program, and nothing says so. A comment of one line at that place would have been enough.

## And three from making the starter
- A ball could not roll down slopes. On a hit both axes were taken back, so the way along the slope was lost in every frame.
- The ramp caught a ball that had just fallen out of it, for ever.
- A comparison, then two shifts, then the branch: the shifts had changed the carry. Balls lost a quarter of their speed instead of an eighth.

The first two showed in the statistics of the C model, before a line of 6502 was written. The third showed in the first comparison.
