# 4 Flippers
A real flipper is a turning lever that meets a rolling ball. The game calculates none of it. That is not laziness: a table gives the player the same shot from the same place every time, and that is what one learns in a pinball game.

## A flipper is a line of heights
For each position of the flipper and each column of pixels: the height at which a ball lies on it. Three positions are enough for the collision. The ball's size is in the heights already.

## Did the line pass the ball?
Before the flippers move, note for each ball whether it is above or below the line. Move. Look again. If a ball was above and is not any more, the flipper has hit it. It does not matter how fast either of them was, nothing can slip through.

`c/flippers.c`
```c
static void Throw(int b, OverFlipper f) {                                                           /* 5:C5F7 */
  BallY[b] = rom8(5, HEIGHTS + f.at); BallYSub[b] = 0; BallUp[b] = 1;
  BallVXLo[b] = rom8(5, 0xC701 + f.along); BallVXHi[b] = rom8(5, 0xC734 + f.along);
  BallVYLo[b] = rom8(5, 0xC668 + f.along); BallVYHi[b] = rom8(5, 0xC69B + f.along) + 1;
  BallLeft[b] = (f.side < 0 ? 0 : f.side) ^ rom8(5, 0xC767 + f.along);
}
```

There are three cases once the line has passed the ball:

| | what happens |
|---|---|
| the flipper is going up | **thrown**: put on the line, speed from a table by column |
| it stands, the ball falls hard | a small hop with a quarter of the speed |
| it stands, the ball is slow | lies on it and rolls: to the tip if the flipper is down, to the pivot if it is held up |

The last line is what makes *catching* a ball possible, and with it aiming.

## The table of shots
Four small tables, indexed by how far out on the flipper the ball lies: speed sideways, speed up, and a side. How fast the ball arrived is ignored completely. This is where the game gets its feel.

## Details that are felt
- **Up at once.** A flipper is up three frames after the button, and the pad is read in the same frame in which the flippers move.
- **Only from above.** A ball below a flipper must not be lifted by it. That is what `BallUnder` is for.
- A tilt switches the flippers off: one test in one place.
