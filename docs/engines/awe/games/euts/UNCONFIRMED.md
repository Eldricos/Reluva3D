# Evil Under the Sun: unconfirmed items

What these pages say that hasn't been confirmed against the original
running. Nothing has been worked out from the code yet; the survey's
first findings are in [PLAN.md](PLAN.md#what-the-survey-found).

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
- **Which systems in `euts.exe` are this game's own** and which are left
  over from another game's code: the survey lists what the strings name
  ([PLAN.md](PLAN.md#what-the-survey-found)); phase 4 settles each from
  the data.

## Guessed

None yet.

## Settled

None yet.
