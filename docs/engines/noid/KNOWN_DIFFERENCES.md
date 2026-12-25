# Avoid the Noid: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md).

## By choice

- **Effects and laughs play at one speed,** 16,576 bits a second, which the
  game aims for on any PC. It really plays them up to a sixth faster on a
  fast one: in DOSBox, at 16,800 set to 1,500 cycles and 18,900 at 9,000
  ([sounds.md](formats/sounds.md#behaviour)).

## Bugs fixed

None yet.

## Not yet as the original

- **It can't be played.** Reluva finds the game, checks its files and reads
  them all; the game itself is still to be written ([PLAN.md](PLAN.md)).
- **Sprites partly off the screen** aren't moved in the steps of 8 pixels
  the original takes there ([pictures.md](formats/pictures.md#behaviour)).

## Additions outside the game

- **Verify Game Files** names every damaged file at once. The original
  stops at the first as it loads it, and can't tell for the four files
  without a checksum.
