# Evil Under the Sun: unconfirmed items

What these pages say that hasn't been confirmed against the original
running. Most of the game was read from `euts.exe` and checked against a
longplay of the original ([TESTING.md](TESTING.md)); what that left open
is below.

## Read from the code, not seen running

- **`act6.txt`'s stray characters**
  ([systems/fingerboard.md](systems/fingerboard.md)): the game keeps them
  on each condition, so act 6's board deals the same seven cards
  whatever has been done, and never Linda's. The longplay never opens
  the board, in act 6 or any other: each of its frames at two a second
  was compared with the board as Reluva draws it, and none came closer
  than 0.73 (a scene that is there scores above 0.8). Reluva drops them ([KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md)).

## Seen running, not traced in the code

None yet.

## Inferred

None.

## Guessed

None yet.

## Settled

- **The chemist's tube in hand under a hotspot's cursor**
  ([systems/chemistry.md](systems/chemistry.md)): hidden (`0x4185ed`), as
  the act 5 longplay shows and Reluva did.
- **The Finger of Suspicion's turning sense**
  ([systems/fingerboard.md](systems/fingerboard.md)): clockwise, from the
  draw's roll (`0x40e5d9`); the magnet's `act 5` act 5 alone
  (`0x40873c`), as Reluva did. The longplay never opens the board.
- **The cursors** ([systems/interface.md](systems/interface.md)), found
  on the way: 18 pictures, and the ring beside the plain arrow; Reluva
  had Orient Express's 16, so the left and right cursors of 18 hotspots
  were wrong, and the bare arrow.
- **The map's moved pins' depth**
  ([systems/timeline.md](systems/timeline.md)): drawn by the z the game
  sets to their y (`0x413030`), the lower over the higher; Reluva had kept
  each pin's own.
- **The torn letter's picked colour**
  ([systems/puzzles.md](systems/puzzles.md)): red, green and blue, the
  fourth unread (`0x439275`); a picked piece pink and opaque, as in the
  longplay. Reluva had faded it as well.
- **A click on Linda's box without the index cards**
  ([systems/puzzles.md](systems/puzzles.md)): the grumble, then the
  hotspot's script (`0x418ff0`, `0x4190ed`), as Reluva did.
- **A click that closes a window** ([systems/inventory.md](systems/inventory.md)):
  the window's alone (`0x418f5c`), as Reluva did.
- **The drop-down's hit test** ([systems/dropdown.md](systems/dropdown.md)):
  by the picture's alpha (`0x4394f0`); Reluva had taken the slots'
  squares alone.

- **Which systems in `euts.exe` are this game's own** and which are left
  over from another game's code: phase 4 settled each from the data. The
  drop-down, the inventory's windows, the suspects' cards, the chemist's
  tests, the timeline and the puzzles are the game's; Orient Express's
  footprints are left unused ([systems/footprints.md](systems/footprints.md)).
