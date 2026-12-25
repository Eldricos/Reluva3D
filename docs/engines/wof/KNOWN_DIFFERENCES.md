# Wheel of Fortune: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md).

## By choice

- **The letters** are Reluva's own, in the style of a PC's
  ([pc-font.md](../../common/graphics/pc-font.md)): the original shows those
  in the PC's ROM.
- **Drawing takes no time.** The original draws as fast as its PC can, visibly
  slowly on one of 1987; every wait it times is kept.
- **`CLIST.DAT`** written by Reluva has zeros where the original leaves
  pieces of older names ([clist.md](formats/clist.md)). Neither reads them.

Those decided on for when it's built are in
[PLAN.md](PLAN.md#decisions).

## Bugs fixed

None yet.

## Not yet as the original

- **It can't be played.** Reluva recognises the game, checks its files, and
  shows what they hold in its data viewer.

## Additions outside the game

- Verify Game Files, which checks the files against the 1987 release's. The
  puzzles, which the game writes to, are checked by their number and
  letters.
- The data viewer ([README.md](README.md#the-data-viewer)).
