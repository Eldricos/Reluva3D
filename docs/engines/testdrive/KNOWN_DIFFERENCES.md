# Test Drive: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md).

## By choice

- **The floppy disk check** isn't there:
  [tdega-exe.md](formats/tdega-exe.md#the-disk-check).
- **EGA only.** CGA, Hercules and the menu that asks for one aren't offered.
- **Keys count while they're held,** and two directions at once. The
  original had the keyboard's own repeat, one key at a time:
  [controls.md](systems/controls.md#in-reluva).
- **A picture a step,** 12.5 a second. The original drew as fast as the
  computer could, though nothing moves between two steps. The windscreen
  breaks in 7 steps: [road-drawing.md](systems/road-drawing.md#in-reluva).
- **One random number a step goes to the drawing.** The original takes one
  each time it draws, so that which cars come depends on how fast the
  computer is: [driving.md](systems/driving.md#random-numbers).

## Bugs fixed

- **A car wrecked within sight of the road's end** finds the end with the
  next car. In the original it misses it, and drives on into the next
  stage's road: [driving.md](systems/driving.md#the-originals-own-mistakes).
  The driving's other mistakes are kept.
- **The Corvette's speed over 199 miles an hour,** which another mistake can
  take it to, is shown as it is. The original draws shapes that aren't
  digits: [dashboard.md](systems/dashboard.md#the-originals-own-mistakes).
- **A car in the place of an obstacle** in the original's list isn't drawn
  as one: [road-drawing.md](systems/road-drawing.md#the-originals-own-mistakes).
  The drawing's other mistakes are kept.

## Not yet as the original

- Only the driving is there: five stages in the first car of `CARS.TXT`, one
  straight after another. There's no intro, choice of cars, gas station,
  scores, demonstration or sound, and no joystick.
- Pixels are shown square. On the screens of the time, 320×200 filled one
  4 wide by 3 high, so everything looked a fifth taller.

## Additions outside the game

- Verify Game Files, which names each file that's missing or damaged. The
  original checks only the scores.
