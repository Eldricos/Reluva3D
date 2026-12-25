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
- **A cut scene that can't be played is passed over,** and those after it
  play. The original ends them all there. It happens only with a
  `CUTSCENE.LST` of the player's own, or a file that's missing.
- **The music's instruments** are Reluva's own, or the player's. The
  original's sound card drivers for FM bring theirs, which can't be copied.
- **Sounds and music are added up as they are.** The original's sound engine
  bends loud sums so that they don't go past the card's range, which makes
  the cut scenes' sounds about four fifths as loud as Reluva's.

## Bugs fixed

None yet.

## Not yet as the original

- **Only the opening plays.** Starting the game plays it, then says that the
  menus and missions aren't there yet, and returns to the launcher.
- **The player's volumes** for music and sounds, in `JEDI.CFG`, aren't read.
  The launcher's are used.
- **A *Standard* install isn't found.** The original reads what such an
  install lacks from the CD. The CD's own `DARK` folder is found.

## Additions outside the game

- **Verify Game Files**, in the launcher, tells a file that's missing or
  damaged. The original finds out only as it opens one.
