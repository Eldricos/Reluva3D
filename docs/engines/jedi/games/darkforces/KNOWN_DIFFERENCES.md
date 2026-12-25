# Dark Forces: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md).

## By choice

- **No CD is asked for.** The original won't start without one, or without
  a `CD.ID` it can take for one
  ([game-files.md](systems/game-files.md#finding-the-cd)). Reluva needs the
  game's files, wherever they were copied from.
- **A level, model or list that points to something that isn't there is
  refused,** with the line it's on: a wall to a vertex or a sector, a
  polygon to a corner. The original follows it wherever it leads. None of
  the game's files do it.

## Bugs fixed

None yet.

## Not yet as the original

- **The game can't be played.** Reluva recognises it, checks its files and
  reads most of them; starting it says so and returns to the launcher.
- **A *Standard* install isn't found.** The original reads what such an
  install lacks from the CD. The CD's own `DARK` folder is found.

## Additions outside the game

- **Verify Game Files**, in the launcher, tells a file that's missing or
  damaged. The original finds out only as it opens one.
