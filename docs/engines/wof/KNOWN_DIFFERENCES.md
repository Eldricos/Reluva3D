# Wheel of Fortune: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md).

## By choice

- **The letters** are Reluva's own, in the style of a PC's
  ([pc-font.md](../../common/graphics/pc-font.md)): the original shows those
  in the PC's ROM.
- **Drawing takes no time.** The original draws as fast as its PC can, visibly
  slowly on one of 1987; every wait it times is kept. Reading its files takes
  none either, so "Please stand by" isn't shown.
- **The random numbers are seeded from the time waited:** how long people have
  taken to choose since the program started, in milliseconds. The original
  counts how often a loop ran, which depends on the PC's speed
  ([playing.md](systems/playing.md#random-numbers)). Either way it's chance.
- **`CLIST.DAT`** written by Reluva has zeros where the original leaves
  pieces of older names ([clist.md](formats/clist.md)). Neither reads them.

Why, and those decided on for what's still to be built, are in
[PLAN.md](PLAN.md#decisions).

## Bugs fixed

None yet.

## Not yet as the original

- **Nothing is saved:** which puzzles have been used, and the champions, are
  forgotten when the game is left. They start as the copy's own files have
  them, so the same first puzzles come each time
  ([answers.md](formats/answers.md#behaviour)).

## Additions outside the game

- Verify Game Files, which checks the files against the 1987 release's. The
  puzzles, which the game writes to, are checked by their number and
  letters.
- The data viewer ([README.md](README.md#the-data-viewer)).
