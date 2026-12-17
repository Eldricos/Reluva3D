# Evil Under the Sun: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md). It runs on
the engine's shared code, so Orient Express's differences
([../motoe/KNOWN_DIFFERENCES.md](../motoe/KNOWN_DIFFERENCES.md)) hold
here too where its code is the same.

## By choice

None yet.

## Bugs fixed

- **`topmenu` left waiting.** The inventory window fully open while
  `topmenu <slot>` shows a slot puts the drop-down up without letting the
  script go on (`0x41a040`). Reluva lets it go
  ([systems/dropdown.md](systems/dropdown.md)). The game's scripts don't
  open the window then.
- **A finger that never stops.** With no row of the act's table holding
  for the card in the dish, the Finger of Suspicion's last swing can end
  past 359 degrees, where its whole degrees never arrive (`0x40f740`).
  Reluva wraps the end into 0..359
  ([systems/fingerboard.md](systems/fingerboard.md)). A row's condition
  would have to change between dealing and the spin.
- **Act 6's Finger of Suspicion.** `act6.txt`'s doubled line ends leave
  two stray characters on every condition, so the game deals the same
  seven cards whatever has been done, never Linda's, and `fosvalid`
  always holds in act 6 (`0x43f6ed`). Reluva reads the conditions without
  them ([systems/fingerboard.md](systems/fingerboard.md)), so the board
  follows the act as the other acts' do.

## Not yet as the original

- **The developers' lists** are in the order of the values' names, where
  the game's are in the order they were first set; and what the code's
  answer calls besides the switch (`0x437370`) isn't followed
  ([systems/developers.md](systems/developers.md)).

- **Saved names** are written in lower case and in the order of their
  names, where the game keeps them as written, in the order they were
  set ([systems/saves.md](systems/saves.md)). Both read either: the game
  loaded a save of Reluva's and played on from it.

## Additions outside the game

- **Screenshots.** Shift+F12 in a game saves the screen as a TGA, under
  `screenshots/` in the game's save folder (F12 elsewhere): F12 is the
  game's, for the developers' code box
  ([systems/developers.md](systems/developers.md)).
