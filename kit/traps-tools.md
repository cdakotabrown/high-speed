# Traps: emulator, assembler, compilers, systems

Met in our two SNES projects, unless a line says otherwise. Where the NES needs another setting or name, the line gives the NES one.

## Mesen2 without a window

| symptom | cause | do |
|---|---|---|
| the prebuilt 2.1.1 ends with `std::bad_cast` | seen on a new Ubuntu | build from source at the pinned commit (`tools/setup.sh`) |
| a rebuilt core has no effect | Mesen writes its own `MesenCore.so` into `~/.config/Mesen2/` at each start | build all of it, not only the core |
| **input does nothing, no error** | no controller is plugged in by default | `Nes.Port1.Type = NesController` in `~/.config/Mesen2/settings.json`; tried on the NES: without it no input arrives. `mesen.py` sets only the SNES entry, and only **if the file exists**: adapt it, and run Mesen once before |
| runs differ | RAM is random at power-on | under `Nes`: `RamPowerOnState = AllZeros`, `RandomizeMapperPowerOnState` and `RandomizeCpuPpuAlignment` = false |
| old or black pictures | on the SNES, frames are skipped when it runs faster than real time | the NES part has no such setting; check with two pictures of a moving scene |
| the picture is one frame old | `endFrame` comes before the picture is handed on (NES: line 240) | read `emu.getScreenBuffer()` there: on the NES 256x240 |
| a script does nothing | errors in Lua are silent | wrap the body in `pcall` and print the error |
| nothing printed | `emu.log` does not go to the terminal; `print` does | `print`; there is no file access from Lua, so print hexadecimal lines |
| script stops early | time limit of the test runner, 100 s | `--timeout=` |
| another mapper or mirroring than the header says | Mesen2's game database overrides the header (read in its source) | compare; `Nes.DisableGameDatabase` turns it off |
| messages about uninitialised memory between the script's lines | the emulator prints them to the same output (seen on the NES) | give your own lines a prefix and filter |
| very slow run | `emu.getState()` or a callback for every instruction | small address ranges; ask for the state late |
| settings of another project change | the settings file is one for the whole user | another reason not to run two projects with different needs at once |

Input is set in an `inputPolled` callback. The exit code is what the script gives `emu.stop(n)`.

## ca65, ld65

| symptom | cause | do |
|---|---|---|
| instruction one byte too short or long | the assembler picked the address size | always write `z:` or `a:` |
| "illegal" opcodes are refused | the default CPU is the plain 6502 | `.setcpu "6502X"`; tried. For codes with several forms use `.byte` |
| a call goes to the wrong bank, no error | every bank has the same addresses, and the linker knows nothing of banks | bank number in each label; a check that caller and target are mapped together |
| mismatch far behind the change | one byte more shifts all that follows | look at the **first** difference of `cmp -l` |

## C and compilers

| symptom | cause | do |
|---|---|---|
| works with gcc, not with clang or on Windows | `rd8(a) \| rd8(a+1) << 8`: the order of the two reads is open | read one after the other in statements of their own |
| wrong only when optimised | signed overflow; memory read through other types | `-fwrapv -fno-strict-aliasing`, or avoid both |
| differs on ARM | `char` is unsigned there | explicit types; test with `-funsigned-char` |
| crash on a 16-bit read at an odd address | alignment | put it together from two bytes |
| links in tests, not on Windows | weak symbols work differently there | in the program every symbol exists once |
| saved states stop matching | state hidden in a C variable | none allowed: check with `nm` that the game's files have no data |
| a program linked here does not start on an older Linux | new versions of functions in a new glibc, sometimes from a harmless maths function | `objdump -T`; own arithmetic or the old versions |
| `%zu` prints nonsense on Windows | `msvcrt` | `__USE_MINGW_ANSI_STDIO=1` |
| large locals crash in a coroutine on Windows | stack limits in the thread's block are not switched | see `pc/coro.c` in the public repo |

## Windows and WSL

| symptom | cause | do |
|---|---|---|
| `UtilAcceptVsock ... accept4 failed` when a Windows program is started from WSL | WSL itself, now and then | run it again |
| environment variables do not arrive | they do not cross by themselves | name them in `WSLENV` |
| the program does not find a file | Linux path | `wslpath -w` |
| files named `...:Zone.Identifier` | a mark on downloads copied from Windows | ignore them in git |
| all passes under Wine, a player reports a fault | Wine is not Windows | say what was tested where |
| pace is fine offscreen, bad for the user | WSL and dummy drivers have no real display | measure on the user's display before you touch timing |
| everything dies at once | memory full. `/tmp` may be memory | large files into `build/scratch/`; look at `free -m` |

## Tests, shell, agents

| symptom | cause | do |
|---|---|---|
| failures that vanish when run alone | two runs share a build or output folder | a folder of its own for each run |
| a command never comes back | a loop or wait without an end | `timeout`, and it must end the whole process group |
| every area passes, all together do not link | two areas define the same function | link and test everything together after each round |
| a command works once, then "no such file" | the folder of the shell changes back between calls | absolute paths |
| tests start the program twice and the second behaves differently | it offers to go on where the last run stopped | a switch in the environment for tests |
| an agent is silent for long | it waits for a permission | the user must look; brief agents to avoid such commands |
| results that are not yours | a wide file pattern in a shared folder | one scratch folder for each agent, exact names |
| packages behave like last week | they were made before the last change | make them last; compare file times |
| random numbers hardly vary | the seed is not used by that scenario (fixed keys) | say so in the results: three seeds of it are one run |
