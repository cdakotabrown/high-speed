# 11 Testing
A pinball game is a machine that goes on by itself for minutes. A tiny mistake at the beginning is another game at the end. You will not find such mistakes by playing.

## Write the logic twice
Once in C or Python on the PC, once in 6502. The first is quick to write and change, and can play a hundred games in a second or two. When it feels right, write the second, let both run with the same buttons and compare **all** of the state after every frame.

The starter does this: `model/model.c` and `src/*.s`. The state is one block of memory in the same order as a C structure, so the comparison is one `memcmp`:

`docs/wiki/example/model/model.c`
```c
frame(want[1]); n++;
if (!memcmp(&S, want, sizeof S)) continue;
printf("frame %ld differs (byte in the state: ROM/model):", n);
```

The first frame that differs names the byte. The one mistake in the logic of the starter's 6502 code was found this way, in the first run.

**The buttons come out of the ROM's own state** (`want[1]` is its pad byte). So it does not matter in which frame the emulator delivered a press, and the test never fails for that.

## Let it run without a window
Mesen2 can run a Lua script without showing anything:

    Mesen --testrunner --timeout=90 game.nes script.lua

The script gives the buttons, stops at an address and prints memory. `docs/wiki/example/test/run.py` is a complete example with screenshots and the longest frame in cycles. The address comes from the linker's label file (`ld65 -Ln`), so it is right after every change.

## Let the model play your table

`docs/wiki/example/Makefile`
```make
play-model: build/model
	build/model play 100 20000
```

It prints how long a ball lives, how often the ramp was made, how often a ball was found lying somewhere, and a map of where balls spend their time. A dark spot on the map is a trap, an empty one is a part of the table nobody reaches.

## Are the tests awake?
A test that always says "fine" is worse than none. Plant a mistake, change gravity from 9 to 10, and see whether it notices. This project does so with 46 mistakes (`make spoil`). In the starter a changed number in `path.s` went unnoticed at first, because the random games never rolled back out of the ramp. Since then half of the games aim, and the test prints the instructions that never ran. First run the check on the good program: once a mistake was "noticed" only because the good one failed
the same test.

## Make rare things happen
Multiball, a full lock, the last bonus: a random player does not get there in hours. Write into memory: "three balls are locked now", into both programs, and go on from there. If a state could not happen in a real game, a crash in it means nothing, so note which ones you forced.

## What numbers cannot tell
Whether it is fun. Play the table every day while you change it, on a real pad if you can.
