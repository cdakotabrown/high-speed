# Templates

## .gitignore
The first file of the project. Folders by default closed, exceptions listed.
```
# Nothing of the game is ever committed: no ROM, nothing extracted from it, nothing made by playing.
/baserom/*
!/baserom/README.md
!/baserom/base.sha1
*.[nN][eE][sS]
*.[uU][nN][iI][fF]
*.[cC][hH][rR]
*.zip
*.7z
*:Zone.Identifier

# the original's code, made from the user's ROM by make disasm
/src/bank*.s
/src/labels.inc
/src/ram.inc
*.cdl

# extracted, captured, played
/assets/
/export/
/screenshots/
/states/
*.bin
*.dmc
*.nsf
*.wav
*.png
*.sav
*.pak
*.cap

# builds, tools, things that are only read
/build/
/reference/
/tools/bin
/tools/src
/tools/dotnet
/.venv
__pycache__/
*.o
*.exe
*.log
```
A drawing or a font of your own that ends in `.png` needs an exception with `!`, one at a time.

## docs/ROM.md
```
# The cartridge
| | | source |
|---|---|---|
| header kind | iNES / NES 2.0 | bytes 0-15 |
| region, maker, year | | header if NES 2.0, else <...> |
| SHA-1 of the file; without the header | | sha1sum |
| mapper, submapper, board | <expected: 119, TQROM> | header; NESdev wiki; Mesen2 |
| PRG ROM, CHR ROM | <...> KiB, <...> KiB | header, file size |
| CHR RAM, work RAM, battery | | header, Mesen2 |
| mirroring | <fixed / by the mapper> | header, mapper page |
| header and Mesen2's database agree | | `emu.getState()`, memory sizes |
| fixed and switchable banks | | mapper registers during play |
| vectors: NMI, RESET, IRQ | | last PRG bank, `$FFFA` |
| logic runs in | main loop / NMI | <how found> |
| wait for the next frame | $...... | <how found> |
| code runs from RAM | yes: $.... / none seen | ram_exec.lua, <scenarios> |
| splits: IRQ, sprite 0, timed loops | | <how> |
| unofficial opcodes run | none seen / <...> | coverage log |
| music player | bank, address; called from <...>; DMC used: yes / no | <evidence> |

## What fits the method
## What needs extra work or is untested
## Results of the tool checks (command and output)
```

## docs/PORT.md
Written by the lead before several agents start.
```
# Parts, owners, interfaces
Goal: <one paragraph>
## Rules            (the hard rules of CLAUDE.md that matter here; what parity mode is)
## The machine      (places for the emulator, processes per agent, length of commands, scratch folders)
## Parts
| part | owner | files | provides |
## Interfaces       (function signatures, who calls them and when)
## Player's files   (names, where they live)
```

## docs/area.md
```
# <Area>: bank <..>, $....-$....
Runs in: <NMI / IRQ / main loop>.
C: c/<area>.c. <Two or three sentences: what this does for the game.>

## <The thing>  (<count> of them; one array for each field)
| address | name | meaning, unit, fraction bits |

## Flow             (what calls what, once per frame or when)
## Tables in ROM    (bank, address, entries, layout)
## Bugs of the original
## Never used
## Checked by       (which tests, what they do not reach)
## Open             (guesses, marked "probably"; questions)
```

## cfg/ram.d/area.txt
For the disassembler you write: address, size, name, all numbers hexadecimal; the rest is a comment. The format is the one our SNES tools used.
```
# <hex address> <hex size> <name> ; meaning, unit
0040 1 PadHeld ; <bits> (address invented)
```
Only memory with one meaning. Bytes used again in another state get a line in the area's document that names the state; scratch bytes of the zero page get no name that promises more.

## cfg/labels.d/area.txt and cfg/entries.d/area.txt
```
# labels: <bank>:<CPU address> <UniqueName> ; comment      (this example is invented)
03:A29E SurfaceAt ; X, Y = position in pixels -> A = kind of surface
# entries: <bank>:<CPU address>     code that only a table or a pushed address reaches
05:9A83
```

## Status table of the areas
In `docs/PORT.md` or `CLAUDE.md`.
```
| area | range | owner | document | C | PASS | FAIL | NODATA | checked by the lead |
```

## cfg/banks.txt
```
# <PRG bank, 8 KiB> <CPU address where it runs> ; evidence
00 8000 ; seen in 12 scenarios
0F E000 ; fixed
```
Two addresses for one bank: write both and tell the user.

## Coverage table
Made by a tool, never by hand. The head of `docs/coverage.md`:
```
Compared: <n> of <m> decoded instructions, <p> %, on <date>, with <command>.
| check | what it compares | instructions |
## Functions      | function | ROM | compared n/m | by |
## Not compared   | range | instructions | why |
```

## docs/DECISIONS.md
Newest last. Rejected ideas belong here, too.
```
## <number>. <title>            <date>
Question: <...>
Decided: <...>, by <user / lead>
Because: <...>
Not chosen: <...>, because <...>
Would change it: <...>
```

## docs/TRAPS.md
```
## <what one sees>
Cause: <...>
Do: <...>
Seen in: <file, command, date>
```

## Handoff note
`build/handoff/<name>.md`, not in git.
```
# <name>, state of <date, time>
Brief: <pasted>
Works, with command and output:
Half done: <file: what is missing>
Open: 1. 2. 3.
Ruled out: <what was tried and why it is not that>
```
