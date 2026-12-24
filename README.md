# High Speed (NES): disassembly, readable C, PC program
The NES pinball game *High Speed*, taken apart to see how it works:

- a **disassembly** that gives the ROM back byte for byte,
- the **whole game in C** (`c/`), compared with the ROM's own code,
- a **PC program** that runs on that C, without any code of the ROM (SDL2),
- a **[wiki](docs/wiki/README.md) for people who want to make a pinball game of their own for the NES**, with a [small table that works](docs/wiki/starter.md) to start from.

**Nothing of the game is in here.** You need your own ROM of it; graphics, sounds and tables are read from that file. The disassembly is made from it on your computer. This project has nothing to do with the owners of the game.

## Start
Linux, or Windows with WSL. Needs `git`, `gcc`, `make`, `python3`, `curl`, for the PC program `libsdl2-dev`.

    # put your .nes file into baserom/ (which one it has to be: docs/ROM.md)
    tools/setup.sh          # builds the assembler (cc65) and the emulator for the tests (Mesen2) inside the project
    make disasm             # makes src/ from your ROM
    make                    # assembles it and compares it with your ROM
    make pc                 # then: build/high-speed

The wiki's starter table needs no ROM: `cd docs/wiki/example && make`.

## Read
| | |
|---|---|
| [docs/how-it-works.md](docs/how-it-works.md) | how the game works, system by system, and the bugs of the original |
| [docs/wiki/](docs/wiki/README.md) | the same knowledge for your own game, with snippets |
| [docs/pc.md](docs/pc.md) | the PC program: keys, and what is known to differ |
| [docs/coverage.md](docs/coverage.md) | what was compared, with numbers |
| [docs/DECISIONS.md](docs/DECISIONS.md), [docs/TRAPS.md](docs/TRAPS.md) | why it is made this way; what cost time |

## How sure is it?
`make test` compares the C with the ROM: single routines, 52 games of up to 24,000 frames, and pictures of the PC program. `make spoil` plants 46 mistakes, and each must be noticed. Not checked: how the PC program sounds next to a real console, real window and controller, and the few instructions that never ran in a comparison ([docs/coverage.md](docs/coverage.md)).
Running freely next to the original from the power switch, the PC program stays on the same frame in 9 of 16 test games; the others part where a bonus stage is loaded or by one tick of the sound player ([docs/pc.md](docs/pc.md)). Saved states and packages do not exist. What is left: [TODO.md](TODO.md).

`CLAUDE.md` and [kit/](kit/README.md) are the working rules and the method: most of this was done by Claude Code.

## Licence
[MIT](LICENSE) for what was written here: tools, tests, documents, the wiki's starter table, the console around the C in `pc/`. It gives no rights to the game itself. *High Speed* belongs to its owners, and the C in `c/` follows their program closely; for a game
of your own start from the [starter table](docs/wiki/starter.md), which has nothing from the cartridge in it.
