# Wheel of Fortune: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md).

## By choice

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
