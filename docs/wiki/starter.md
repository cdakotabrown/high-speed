# The starter table
A small pinball game for the NES, written for this wiki: plunger, two flippers, three bumpers, two slingshots, a ramp, score, three balls, sound. NROM, 16 KiB of program of which 9 are used. It runs in Mesen2; it has **not** been tried on a real console.

    cd docs/wiki/example
    make                                    # build/pinball.nes; needs python3 and cc65 (tools/setup.sh builds that)
    make play-model                         # the C model plays 100 games and tells how the table behaves
    make test MESEN=/path/to/Mesen          # the ROM against the model, frame by frame

| button | does |
|---|---|
| START | new game |
| down | pull the plunger, let go to shoot |
| left / A or B | flippers |
| SELECT | another ball, to try things |

## What is where
| file | what |
|---|---|
| `gen_table.py` | **the table**: shapes, flippers, paths. Makes the picture, the collision map, all number tables |
| `src/main.s` | memory, start, main loop, interrupt, order of a frame |
| `src/math.s` | random numbers, multiplication, x and y to angle and speed and back |
| `src/ball.s` | gravity, walking, collision, bounce |
| `src/path.s` | paths, plunger |
| `src/flipper.s` | flippers |
| `src/rules.s` | score, losing a ball, a ball that lies still |
| `src/draw.s`, `src/sound.s` | sprites, digits; effects |
| `model/model.c` | the same game logic in C |
| `test/run.py` | the comparison in Mesen2 |

## Change the table
Everything is in the first lines of `gen_table.py`:

`docs/wiki/example/gen_table.py`
```python
PATHS = [
    dict(points=[(228, 214), (228, 84), (222, 60), (204, 47), (174, 43)], slope=6, peak=255, exit=200),            # plunger lane
    dict(points=[(30, 112), (30, 62), (60, 44), (112, 38), (160, 46), (188, 66), (196, 96)], slope=5, peak=122, exit=128),  # ramp
]
```

`make` tells how many tiles are used (256 fit) and stops if a path ends in a wall. `build/table.ppm` shows the walls as the ball feels them. Then `make play-model`: does the ball live long enough, does it reach everything, does it lie somewhere?

**If you change a rule**, change it in `model/model.c` and in `src/`, and run `make test`. New state goes into the block in `src/main.s` and into the structure of the model, at the same place.

## What was checked
Six games of 6,000 frames in Mesen2, half with random buttons, half with a script that aims: after every frame all of the state is the same in the ROM and in the model. All instructions but two ran in them (a limit for speed at the end of a path, and a score
beyond 99,999,999). The longest frame took 9,847 of about 29,780 cycles. In 100 model games of 20,000 frames no ball was ever inside a wall, and one lay
still for a second 73 times and was thrown out.

## What it does not have
In the order in which I would add it:
1. balls that hit each other ([page 7](07-multiball.md)),
2. targets, lanes and lamps, and with them a game to play ([page 6](06-rules.md)),
3. outlanes: now a ball is lost only between the flippers, and the table is too kind,
4. nudging and tilt,
5. music ([page 10](10-sound.md)),
6. a title screen and high scores,
7. a second screen and scrolling, with a mapper ([page 8](08-screen.md)).
