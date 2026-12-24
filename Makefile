# High Speed (NES). make = rebuild the ROM from src/ and compare its SHA-1; make disasm = regenerate src/ from the ROM and cfg/
AS = tools/bin/ca65
LD = tools/bin/ld65
OBJ = $(patsubst src/%.s,build/obj/%.o,$(sort $(wildcard src/*.s)))
all: build/game.nes
	sha1sum -c baserom/base.sha1
build/game.nes: $(OBJ) src/nes.cfg
	$(LD) -C src/nes.cfg -o $@ $(OBJ)
build/obj/%.o: src/%.s src/labels.inc src/ram.inc src/nes.inc build/base.nes
	@mkdir -p build/obj
	$(AS) -I src -o $@ $<
# a copy of the ROM in baserom/, if it is the right one; the file there is only read
build/base.nes:
	python3 tools/get_base.py
disasm: build/base.nes
	@mkdir -p src build/gen
	python3 tools/disasm.py
.PHONY: all disasm

# the C, and the referee that compares it with the ROM's code
CC = gcc
CFLAGS = -std=gnu11 -O2 -Wall -Wextra -Wno-missing-field-initializers -fwrapv -fno-strict-aliasing -Ibuild/gen -Ic
C_SRC = $(wildcard c/*.c)
build/referee: $(C_SRC) c/game.h c/tests/referee.c c/tests/play.h tools/emu/nes.c tools/emu/nes.h build/gen/ram.h
	@mkdir -p build/obj
	$(CC) -O2 -Dprg=emu_prg -c -o build/obj/nes_emu.o tools/emu/nes.c
	$(CC) $(CFLAGS) -o $@ $(C_SRC) c/tests/referee.c build/obj/nes_emu.o -Wl,--wrap=PlaySpeech

build/twin: $(C_SRC) c/game.h c/tests/twin.c c/tests/play.h tools/emu/nes.c tools/emu/nes.h build/gen/ram.h
	@mkdir -p build/obj
	$(CC) -O2 -Dprg=emu_prg -c -o build/obj/nes_twin.o tools/emu/nes.c
	$(CC) $(CFLAGS) -o $@ $(C_SRC) c/tests/twin.c build/obj/nes_twin.o -Wl,--wrap=PlayMusic,--wrap=ChangeMusic

# every byte of memory after each call and each frame; "hybrid" = the game is played on the C
test: all build/referee build/twin build/pctest
	@mkdir -p docs; tools/test.sh
spoil:
	tools/spoil.sh
check-core:
	python3 tools/check_core.py | cut -c1-400
# the PC program next to the ROM from the power switch, the same buttons, nothing put right on the way: whole games (pc/free.c)
free: build/pcfree
	bash tools/free.sh 9000 1 9 17 25 33 41
.PHONY: test spoil check-core free

# the PC program: the C, a console around it (pc/), no code of the ROM
PC_SRC = $(C_SRC) pc/console.c pc/apu.c
build/pctest: $(PC_SRC) c/game.h pc/console.h pc/test.c c/tests/play.h tools/emu/nes.c build/gen/ram.h
	@mkdir -p build/obj
	$(CC) -O2 -Dprg=emu_prg -c -o build/obj/nes_pc.o tools/emu/nes.c
	$(CC) $(CFLAGS) -o $@ $(PC_SRC) pc/test.c build/obj/nes_pc.o -lm -Wl,--wrap=hw_write
# a free run of the PC program next to the ROM from the power switch: does it stay on the same frame? (pc/free.c)
build/pcfree: $(PC_SRC) c/game.h pc/console.h pc/free.c c/tests/play.h tools/emu/nes.c build/gen/ram.h
	@mkdir -p build/obj
	$(CC) -O2 -Dprg=emu_prg -c -o build/obj/nes_free.o tools/emu/nes.c
	$(CC) $(CFLAGS) -g -no-pie -finstrument-functions -finstrument-functions-exclude-file-list=pc/,tools/ -o $@ $(PC_SRC) pc/free.c build/obj/nes_free.o -lm -Wl,--wrap=hw_write,--wrap=hw_read
pc: build/high-speed
build/high-speed: $(PC_SRC) c/game.h pc/console.h pc/main.c build/gen/ram.h
	$(CC) $(CFLAGS) $(shell sdl2-config --cflags) -o $@ $(PC_SRC) pc/main.c $(shell sdl2-config --libs) -lm
.PHONY: pc
