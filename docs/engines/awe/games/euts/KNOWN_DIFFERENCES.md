# Evil Under the Sun: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md). The game
isn't playable yet ([PLAN.md](PLAN.md)), so these sections fill as it is.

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

## Not yet as the original

- **Ctrl with the game's keys.** The game takes P, S, L, I, F2 and F3
  only with Ctrl up (`0x419669`); Reluva takes them either way
  ([systems/saves.md](systems/saves.md)).
- **It isn't played yet** ([PLAN.md](PLAN.md)): its files are read, its
  scenes not yet.

## Additions outside the game

None yet.
