# Evil Under the Sun: unconfirmed items

What these pages say that hasn't been confirmed against the original
running. Most of the game was read from `euts.exe` and checked against a
longplay of the original ([TESTING.md](TESTING.md)); what that left open
is below.

## Read from the code, not seen running

None yet.

## Seen running, not traced in the code

None yet.

## Inferred

- **The map's moved pins' depth**
  ([systems/timeline.md](systems/timeline.md)): the game sets a moved
  pin's z to its y; whether that reorders them wasn't traced. Reluva keeps
  each pin's own.
- **The chemist's tube in hand under a hotspot's cursor**
  ([systems/chemistry.md](systems/chemistry.md)): read as hidden there
  (`0x4185ed`); not seen in the original.
- **The Finger of Suspicion's turning sense**
  ([systems/fingerboard.md](systems/fingerboard.md)): that angles grow
  clockwise, from the actions' angles matching the dial's labels; the
  magnet's `act 5`, taken as act 5 alone.
- **`act6.txt`'s stray characters**
  ([systems/fingerboard.md](systems/fingerboard.md)): each line ends in
  CR LF NUL CR LF NUL; how the game's condition reader takes the two
  characters that leaves wasn't traced. Reluva drops them.
- **The torn letter's picked colour**
  ([systems/puzzles.md](systems/puzzles.md)): taken as green and alpha
  × 0.75, the colour's order read from Orient Express.
- **A click on Linda's box without the index cards**
  ([systems/puzzles.md](systems/puzzles.md)): whether the grumble or the
  hotspot under it runs first wasn't traced.
- **A click that closes a window** ([systems/inventory.md](systems/inventory.md)):
  whether it also reaches the scene (`0x41b490`). Reluva takes it as the
  window's.
- **The drop-down's hit test** ([systems/dropdown.md](systems/dropdown.md)):
  whether the picture's own test (`0x4394f0`) is by its pixels. Reluva
  takes the slots' squares alone, which lie inside the picture.

## Guessed

None yet.

## Settled

- **Which systems in `euts.exe` are this game's own** and which are left
  over from another game's code: phase 4 settled each from the data. The
  drop-down, the inventory's windows, the suspects' cards, the chemist's
  tests, the timeline and the puzzles are the game's; Orient Express's
  footprints are left unused ([systems/footprints.md](systems/footprints.md)).
