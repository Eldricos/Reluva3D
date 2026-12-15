# Wheel of Fortune 2003: unconfirmed items

What Reluva does that hasn't been checked against the running original.

## Read from the code, not seen running

- **The puzzles' category byte names the program's table at 0x47e3f8:**
  the categories it gives fit their puzzles throughout, but the code
  reading the byte isn't found yet
  ([puzzles.md](formats/puzzles.md#categories)).

## Seen running, not traced in the code

- **The fonts it adds aren't needed to reach the menu:** the program
  adds four from Windows' folder, which its setup doesn't install, and
  runs on without them; what it draws with them isn't known yet
  ([hosting.md](systems/hosting.md#its-start-up-as-run)).
- **Indeo's message 0x5001 can be ignored:** the movies come out right
  without its options being applied; what its fields ask for isn't
  known ([hosting.md](systems/hosting.md#what-it-uses-of-windows)).

## Inferred

- **The sprites' palettes are blue, green, red:** chosen by drawing
  them over the backgrounds, which they fit only that way; the code
  drawing them isn't traced ([uap.md](formats/uap.md#palette-entries)).
- **What the sprites' fields mean:** their size, place, kind, colour
  count and alpha are known by what they do to the picture, not from
  the program ([uap.md](formats/uap.md)).
- **A puzzle's rows hold whole words:** where two rows run edge to edge
  they are read as two words ([puzzles.md](formats/puzzles.md#records)).

## Guessed

None yet.

## Settled

- **The game reads its movies from the CD:** it looks from C: to Z: for
  a CD-ROM labelled `WHEEL3`, and takes `DATA\` and `VIDEO\` from it
  (`0x40d050`, seen running); the import is given that label
  ([hosting.md](systems/hosting.md#its-start-up-as-run)).
