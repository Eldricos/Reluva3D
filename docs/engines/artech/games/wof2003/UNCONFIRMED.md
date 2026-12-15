# Wheel of Fortune 2003: unconfirmed items

What Reluva does that hasn't been checked against the running original.

## Read from the code, not seen running

- **The puzzles' category byte names the program's table at 0x47e3f8:**
  the categories it gives fit their puzzles throughout, but the code
  reading the byte isn't found yet
  ([puzzles.md](formats/puzzles.md#categories)).

## Seen running, not traced in the code

None yet.

## Inferred

- **The sprites' palettes are blue, green, red:** chosen by drawing
  them over the backgrounds, which they fit only that way; the code
  drawing them isn't traced ([uap.md](formats/uap.md#palette-entries)).
- **What the sprites' fields mean:** their size, place, kind, colour
  count and alpha are known by what they do to the picture, not from
  the program ([uap.md](formats/uap.md)).
- **A puzzle's rows hold whole words:** where two rows run edge to edge
  they are read as two words ([puzzles.md](formats/puzzles.md#records)).
- **The game reads its movies from the CD:** an import puts `Video/` in
  the game's folder, beside `Wheel3.exe` and `Data/`. It rests on the
  install having no movies, and on the paths and the "insert the CD"
  message in the program; where it looks for them, and in what
  order, is for the hosted game to show (Phase 4)
  ([game-files.md](systems/game-files.md#the-cd-and-the-install)).

## Guessed

None yet.

## Settled

None yet.
