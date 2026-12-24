# Decisions
## 1. As far as readable C            2026-12-23, replaced by 5
Question: how far does the project go?
Decided: disassembly that rebuilds the ROM, then C that explains the game; no PC program for now. By the lead, from the user's words "build out the c code for this game, i wanna see how it works".
Because: that is what was asked. The stop after phase 1 was left out, since it belongs to the command "start".
Would change it: the user asks for the PC program.
## 2. An emulator core of our own as the referee            2026-12-23
Decided: `tools/emu`, a small NES with an interpreter, by the lead.
Because: a test needs to stop the game anywhere, run one routine alone and go back, thousands of times a second. Mesen2 is the reference for the core itself (`make check-core`).
## 3. The C works on the original's memory            2026-12-23
Decided: all state stays in `ram[]` at the original's addresses, tables are read from the player's ROM.
Because: then every byte can be compared, also what bugs write to the wrong place, and no data of the game is in the C.
## 4. Bytes left out of the comparison            2026-12-23
Decided: the upper half of the stack page, and 23 scratch bytes, those only in calls in which the ROM wrote them.
Because: the C has no stack. Evidence that nobody reads the scratch: `hybrid` fills it with random values after each frame. Two bytes, `$35` and `$37`, are read later (game-over colours) and are therefore not scrambled there.
Skipped are altered states from which the ROM does not come back, or in which it takes the ball's picture from its own stack. They are counted in `docs/coverage.md`.
Added 2026-12-24: also skipped, in altered states only, are sound lists and picture lists that begin or lead outside the ROM (`wild` in `c/tests/referee.c`), and a ball beside the picture. Real calls are never skipped for these reasons.
## 5. The whole game, and a PC program            2026-12-24
Decided: everything is converted to C, and a native program runs on it. From the user's words "i want the full game done go".
## 6. The PC program is the hand-written C, with a console around it            2026-12-24
Decided by the lead. Because: the C was there and compared; a machine translation would have been a second version of the game that explains nothing. The picture is drawn as on the console, since the split screen, the bent title and the ball's tiles depend on it.
Costs: at first times were only near the original's. Since `make free` (see `docs/pc.md`) the screens, the sound player and the interrupts carry the cycles of the original's instructions (`hw_spend`), counted from the listing, so that a free run keeps to the original's frames far longer; where it still parts is in `docs/pc.md`. That makes those files longer to read; play itself is left without them.
## 7. Compared by whole games            2026-12-24
Decided: `c/tests/twin.c` runs the C alone from power on. Because: with it no byte has to be left out for being scratch, except the stack.
The hybrid run is limited to frames of play (`T=PlayFrame`): the rest is covered by the twin. Its colours of unused rows of the best ten are left out, since they come from scratch bytes (written down in the test).
In games numbered from 100 on, things are forced by writing into memory, the same into both. If the original itself crashes from that, the game ends and is reported as ended early.
