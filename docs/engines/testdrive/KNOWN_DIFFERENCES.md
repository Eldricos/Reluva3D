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
- **A controller** works without being chosen by Ctrl-J, and the screen that
  sets up a joystick isn't there: the launcher calibrates it.
- **7, 9, 1 and 3** are only a gear up or down. In the original, with a
  joystick that moves the gear lever itself, they push it aslant, as its
  button and a direction still do.
- **The scores** are written to Reluva's folder for the game. The install's
  `SCORES` is only read, for the first ones; without it the table is empty,
  where the original stops: [scores.md](formats/scores.md#in-reluva).
- **Keys typed just before a stage** do nothing, but for a direction that's
  still held. In the original the last is the drive's first:
  [screens.md](systems/screens.md#in-reluva).
- **Ctrl-Q, Ctrl-S and Ctrl-P** count when they're pressed. The original gets
  to them when it next looks at the keyboard:
  [screens.md](systems/screens.md#in-reluva). In a pause Ctrl-P ends it, where
  the original then takes two keys more:
  [controls.md](systems/controls.md#in-reluva).
- **A picture a step,** 12.5 a second. The original drew as fast as the
  computer could, though nothing moves between two steps. The windscreen
  breaks in 7 steps: [road-drawing.md](systems/road-drawing.md#in-reluva).
- **One random number a step goes to the drawing.** The original takes one
  each time it draws, so that which cars come depends on how fast the
  computer is: [driving.md](systems/driving.md#random-numbers).

## Bugs fixed

- **Three changes of picture,** to black and to the gas station, and to black
  after the last car, take the time that the original sets for them but
  doesn't wait for: [screens.md](systems/screens.md#the-originals-own-mistakes).
  The screens' other mistakes are kept.
- **Letters typed quickly in a name** all count. The original loses all but
  the last of those typed between two looks at the keyboard.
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

- **The sound** is the wave that the speaker was given. A PC's own, small and
  in its case, made it thinner, by how much isn't known. *Small Speaker* in
  Game Settings is an approximation:
  [pc-speaker.md](../../common/audio/pc-speaker.md#a-small-speaker).

## Additions outside the game

- Every control can be put on any key, button, stick or wheel. The original's
  were fixed: [controls.md](systems/controls.md#in-reluva).
- A racing wheel that the car's wheel follows, and an H-pattern shifter that
  sends the gear lever straight to its gear.
- *Smooth Driving* draws the road between the driving's steps too, if that's
  chosen: [road-drawing.md](systems/road-drawing.md#smooth-driving).
- *Picture Shape* shows the pixels square, if that's chosen. Otherwise the
  picture is 4 by 3, a fifth taller, as on the screens of the time.
- *Manual Pause* (Pause/Break), which stops everything, on any screen.
- Closing the game while a name's being typed keeps the score.
- Verify Game Files, which names each file that's missing or damaged. The
  original checks only the scores.
