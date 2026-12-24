# Scripts that exist already

All of them were written for two **SNES** games. This page says which carry over to the NES, and what must change. Read a script before you use it.

| source | where | who has it |
|---|---|---|
| **Umihara Kawase** port, public, MIT licence | https://github.com/cdakotabrown/umihara-kawase, this page was checked against commit `b417c6f` | everybody |

```
git clone https://github.com/cdakotabrown/umihara-kawase reference/umihara-kawase
git -C reference/umihara-kawase checkout b417c6f
```
`reference/` is ignored by git. Copy what you take into your own `tools/`, keep a line saying where it is from and the licence text with it, and adapt the copy.

## Mesen2 with NES games
The scripts build Mesen2 at commit `b9fa69d`. The names below were read in that source **and tried** without a window, on a tiny test ROM of our own (mapper 119, no game).

**Memory types** (`emu.memType`):

| SNES name in our scripts | NES name | bytes |
|---|---|---|
| `snesMemory` | `nesMemory`, the CPU's view | 64 KiB |
| `snesWorkRam` | `nesInternalRam` | 2048 |
| `snesPrgRom` | `nesPrgRom`: offsets **without** the 16 header bytes | PRG size |
| `snesSaveRam` | `nesSaveRam` (battery), `nesWorkRam` (without) | board; for our test ROM the emulator offered 8192 work RAM although a cartridge may have none |
| `snesVideoRam` | `nesNametableRam`, `nesChrRam`, `nesChrRom`; `nesPpuMemory` is the picture chip's view | 2048; 8192 for mapper 119; ROM |
| `snesCgRam` | `nesPaletteRam` | 32 |
| `snesSpriteRam` | `nesSpriteRam` | 256 |

`emu.cpuType.snes` becomes `emu.cpuType.nes`. There is no second CPU.

**State names** (`emu.getState()`):

| SNES | NES |
|---|---|
| `cpu.k`, `cpu.dbr`, `cpu.d` | do not exist. The bank is found with `emu.convertAddress(pc).address`, which gives the PRG offset; look at `.memType` too, since code may run in RAM, and at `nil` |
| `cpu.pc`, `cpu.a`, `cpu.x`, `cpu.y`, `cpu.sp`, `cpu.ps` | the same names; `sp` is 8 bits, the stack is `$0100 + sp` |
| `masterClock` | counts CPU cycles; also `cpu.cycleCount` |
| `ppu.vramAddress`, `ppu.layers[n]...`, `ppu.oam...` | `ppu.videoRamAddr` (v), `ppu.tmpVideoRamAddr` (t), `ppu.xScroll`, `ppu.writeToggle`, `ppu.scanline`, `ppu.cycle`, `ppu.control.*`, `ppu.mask.*`, `ppu.statusFlags.*` |
| | mapper 119: `mapper.registers0` to `mapper.registers7`, `mapper.prgMode`, `mapper.chrMode`, `mapper.irqCounter`, `mapper.irqReloadValue`, `mapper.irqEnabled` |
| | sound: `apu.square1.*`, `apu.square2.*`, `apu.triangle.*`, `apu.noise.*`, `apu.dmc.*`, `apu.frameCounter.*` |

**Events and behaviour, as seen in the test:**
- `endFrame` comes at line 240, `inputPolled` once at line 241, just before the NMI. Input set there is what the game reads in that frame.
- `emu.getScreenBuffer()` gives 256x240 = 61440 colours, without borders if no overscan is set.
- Buttons: `a b select start up down left right`. Others do not exist.
- A callback with an address range in `nesPrgRom` fires for that ROM code; tried with a fixed bank, and by the source it holds wherever the bank is mapped. The address it is given is still the CPU's. This is the right way to watch one routine.
- Callbacks work with `$4016`, `$2007`, mapper registers: use `nesMemory` addresses. No mirrors in upper banks as on the SNES, but `$2000-$2007` repeat up to `$3FFF`.
- **Without `Nes.Port1.Type = NesController` in the settings the game got no input at all, and no error.** It is not set by default. `mesen.py` sets only the SNES entry.
- `Nes.RamPowerOnState` was already `AllZeros`. Also keep `RandomizeCpuPpuAlignment` and `RandomizeMapperPowerOnState` off. There is no setting for frame skipping in the NES part; check with pictures that none are missing.
- The settings file is the user's, shared by all projects. Change only these NES entries.

## Take over on the first day (public)

| file | does | change |
|---|---|---|
| `tools/setup.sh`, `tools/requirements.txt`, `tools/mesen/Mesen` | builds cc65 and Mesen2, starts the emulator | nothing |
| `tools/game.py` | the one place with the ROM's name | three names: `build/base.nes`, `build/game.cdl` |
| `tools/mesen.py` | runs a Lua script without a window, seeds side by side, six places for the whole machine | `ensure_controller()`: the entries under `Nes` as above |
| `tools/lua/random_input.lua` | seeded random keys, scripts, changes to memory, end | button list without `x y l r`; `snesWorkRam` → `nesInternalRam`; a rhythm that suits pinball: plunger, flippers |
| `tools/shots.py`, `tools/lua/shots.lua`, `tools/rgbpng.py` | pictures, and a sheet of them | nothing seen that depends on the console; not tried |
| `tools/cdl.py`, `tools/lua/cdl_capture.lua` | coverage log over scenarios | `nesPrgRom`; a second log for `nesChrRom`; add the address at which each bank ran |
| `tools/code_map.py` | the log as text, and back | `SIZE` = PRG size |
| `tools/lua/watch.lua` | each change of chosen bytes, with the writer | `nesMemory`, `nesInternalRam`; drop the extra banks; print PRG offset instead of `cpu.k` |
| `tools/lua/ram_exec.lua`, `tools/lua/hits.lua` | code in RAM; calls of routines | ranges `$0000-$07FF` (and `$6000-$7FFF`); `nesPrgRom` offsets for routines |
| `Makefile` | targets | names; the shape of `check` and `disasm` |

## Must be written for the NES

| instead of | write |
|---|---|
| `tools/rominfo.py` | a reader of the iNES / NES 2.0 header |
| `tools/disasm.py`, `src/snes.inc` | a 6502 disassembler for banks: same idea (log + ROM + names → source, `?` for lines nobody saw run, `.incbin` for the rest, an export for other tools), other opcode table, `cfg/banks.txt`, and the tricks in [2-understand.md](2-understand.md). Names for `$2000-$2007`, `$4000-$4017` and the mapper |
| `tools/rom_exec.py`, `tools/fuzz/objects/emu.c` | a 6502 interpreter with banks, unofficial opcodes included. Test it first with a public CPU test (nestest is a well-known one) and with captures |
| `c/game.h` | `ram[0x800]`, ROM by bank and address |
| `pc/snes/` | a renderer for the 2C02, the mapper, the sound chip |
| `pc/lakesnes/`, `tools/check_spc.py`, `tools/check_mixer.py`, `tools/spc_dis.py` | nothing: they are for the SNES's sound processor |

In ca65: `.setcpu "6502X"` knows `lax sax dcp isc slo anc alr axs` and others; `lda a:$0010` forces three bytes. Both tried.

## Patterns that carry over (public)

| file | the idea to keep | change |
|---|---|---|
| `tools/functest.py`, `tools/lua/fn_capture.lua`, `c/tests/test.h`, `c/tests/harness.c` | capture a routine's registers and RAM at entry and exit, run the C, compare | 2 KiB instead of 128; registers; the return address on an 8-bit stack; **bank registers belong into the capture**; hook by PRG offset |
| `tools/fuzz/caps.c`, `tools/fuzz/run.sh` | start from captures, look for states that run new code | interpreter, memory, impossible states |
| `tools/coverage.py` | which instructions ran inside a passing comparison | offsets, list of checks |
| `tools/check_all.py` | runs all checks side by side with time limits | the list of jobs |
| `tools/pclockstep.py`, `tools/lua/u_lockstep.lua`, `pc/parity.c`, `pc/parity.h` | the lockstep log and its replay | addresses, memories, exclusions |
| `tools/lua/u_live.lua` | bytes read before they are written: evidence for exclusions | names, the frame's end |
| `pc/coro.c`, `pc/coro.h` | a second stack | nothing |
| `pc/host.c`, `pc/state.c`, `pc/window.c`, `pc/settings.c`, `pc/menu.c` | host, states and rewind, window, settings, menu | to read, then write your own |
| `tools/check_state.py`, `tools/check_video.py`, `tools/check_frontend.py`, `tools/check_assets.py` | how these are tested | to read |
| `packaging/rom_check.py` | do 32 bytes in a row of any file also occur in the ROM? | nothing but the text |
| `packaging/linux/old_glibc.c`, `packaging/make_packages.py`, `packaging/compare_builds.py`, `CMakeLists.txt` | packages and their checks | names, lists |

Documents worth reading as models: its `docs/GUIDE.md`, `docs/PORT.md`, `docs/parity.md`, `docs/state.md`, `docs/ENHANCED.md`.
