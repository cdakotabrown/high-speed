# make            builds build/pinball.nes          needs python3, ca65 and ld65 (cc65)
# make play-model the C model plays 100 games and tells how the table behaves
# make test       the ROM in Mesen2, compared with the model frame by frame: make test MESEN=/path/to/Mesen
CA65 ?= $(or $(wildcard ../../../tools/bin/ca65),ca65)
LD65 ?= $(or $(wildcard ../../../tools/bin/ld65),ld65)
all: build/pinball.nes
build/tables.inc: gen_table.py
	python3 gen_table.py build
build/pinball.nes: build/tables.inc nrom.cfg $(wildcard src/*)
	$(CA65) -g -l build/main.lst -o build/main.o src/main.s
	$(LD65) -C nrom.cfg -Ln build/labels.txt -m build/map.txt -o $@ build/main.o
build/model: build/tables.inc model/model.c
	gcc -O2 -Wall -Wextra -Ibuild -o $@ model/model.c
play-model: build/model
	build/model play 100 20000
test: build/pinball.nes build/model
	MESEN="$(MESEN)" python3 test/run.py
clean:
	rm -rf build
.PHONY: all play-model test clean
