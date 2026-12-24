# To do
State of 2026-12-24. Done: the ROM rebuilt byte for byte, the whole game in C, a PC program on it, the [wiki](docs/wiki/README.md) with a [starter table](docs/wiki/starter.md).
Start again with `make && make test` (a few minutes; it must end with `test: PASS`). What is known to differ: [docs/pc.md](docs/pc.md).

## Needs a person
- [ ] Play `build/high-speed` in a real window, with keys and with a controller. Only SDL's dummy drivers were used so far.
- [ ] Listen to the PC program's sound next to Mesen2. Which values go to the sound unit is compared, how they sound (`pc/apu.c`) is not.
- [ ] Play the starter table and try it on a real NES or a flash cartridge.

## The PC program keeps the original's frames
`tools/free.sh 20000 1001 1002 ...` runs both from the power switch with the same buttons. 9 of 16 games (seeds 1001 to 1016) have no difference.
- [ ] **Loading a bonus stage** (`LoadStage` in `c/stages.c`, states `$42` to `$44`): count its cycles. Seeds 1001, 1004, 1006, 1009. This is the biggest one.
- [ ] One tick of the sound player more or less on the count screen and the best ten: `PLAY_BEFORE_COUNT` in `c/frame.c` is an estimate. Seeds 1011, 1012, 1014.
- [ ] Not counted yet: entering a name, results of several players, the pause menu, the frames of the count screens.
- [ ] One bonus stage drops frames in the original (state `$2A`); the PC program does not.
- [ ] A player for the check that gets to multiball: none of the 16 games did.
- [ ] More of the counted times against Mesen2. Routine by routine they were only compared with `tools/emu`.

How to look: `WORK=1`, `SUM=1`, `PROF=` of `tools/free.sh`, and `python3 tools/cyc.py <bank>:<from> <to>` for the cycles of a listing.

## Tests
- [ ] 207 of 22137 known instructions never ran in a comparison: `python3 tools/uncovered.py` lists them.
- [ ] The first picture after a bonus stage differs (`tools/pcwork.sh`, counted apart).
- [ ] Add some seeds from 1000 to `make free` when they pass.

## Understanding
- [ ] Names for the many addresses that have none in `cfg/labels.d/` and `cfg/ram.d/`.
- [ ] Graphics and tables as files made from the player's ROM (`kit/2-understand.md`, phase 4); now they are read from the ROM at run time.

## Extras for the PC program
- [ ] Saved states and rewind
- [ ] Settings, keys that can be changed, high scores that are kept
- [ ] Packages for Linux and Windows, without anything of the game in them (`kit/4-player.md`)

## The starter table, for a game of one's own
In this order, see [docs/wiki/starter.md](docs/wiki/starter.md):
- [ ] Balls that hit each other
- [ ] Targets, lanes, lamps, and rules that make a game of them
- [ ] Outlanes, nudging, tilt
- [ ] Music, title screen, high scores
- [ ] A second screen with scrolling, on a mapper such as MMC3
