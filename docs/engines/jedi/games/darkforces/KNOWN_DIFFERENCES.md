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
  play. The original says that it can't load it, and ends them all there. It
  happens only with a `CUTSCENE.LST` of the player's own, or a file that's
  missing.
- **The player's files are Reluva's own.** The agents and settings are kept in
  Reluva's folder for the game. The install's are read until there are some,
  and never written. One that's damaged is passed over, where the original
  replaces it with an empty one.
- **Agents with the same name** keep the order the file has them in. In the
  original they can change places each time the list is sorted.
- **The cut scenes' music at volume 0** is silent. The original then plays it
  at the missions' music volume.
- **A joystick's places aren't measured.** *Calibrate Joystick* goes through
  its steps and turns the joystick on, but leaves the numbers in `JEDI.CFG`
  as they are. Without one, the original turns it off as it starts, and
  Reluva doesn't.
- **As many sounds play at once as there are.** The original plays 8, or what the
  installer was told, and leaves out those that matter least.
- **The mouse's own speed** in the system counts, where DOS had its driver's. The
  sensitivity in the game changes it as the original's does, as far as is known
  ([UNCONFIRMED.md](UNCONFIRMED.md#inferred)).
- **The music's instruments** are Reluva's own, or the player's. The
  original's sound card drivers for FM bring theirs, which can't be copied.
- **A mission always begins cold.** In the original the time till which it's hot
  ([music.md](systems/music.md#when-its-a-fight)) is left from the mission before, which can make
  the first fight begin with another notice, if it's in the first seconds.
- **Sounds and music are added up as they are.** The original's sound engine
  bends loud sums so that they don't go past the card's range, which makes
  the cut scenes' sounds about four fifths as loud as Reluva's.

## Bugs fixed

- **A camera exactly on a wall or a corner.** The original divides by 0 there and
  stops (`0x52257`, `0x5233c`, `0x538ca`), or draws nothing. Reluva draws what
  can be seen.
- **What an earlier picture left behind.** Where a wall's upper and lower parts
  are both out of the picture, the original keeps the wall's distance from the
  picture before, and may show or hide something by it. Reluva starts each picture
  clean.

- **A trigger stuck for good.** In the original, one that waits for the elevators'
  turn to be over ([machinery.md](systems/machinery.md#triggers)), and hears of
  something more meanwhile, can wait for ever, and no trigger works from then on.
  Reluva's goes on. It didn't happen in the walks compared.

## Not yet as the original

- **Some enemies aren't in the missions:** the Kell dragons, Boba Fett, the Dark
  Troopers, the welding arms and the turrets, nor what the generators would make
  (`KELL`, `BOBA_FETT`, `D_TROOP1` to `3`, `WELDER`, `TURRET`, `GENERATOR`). They're seen
  where they stand, but do nothing, so a mission that ends with one's death can't
  be won. The Secret Base has none. Phase 9 of [PLAN.md](PLAN.md#phases).
- **The cheats** aren't there. Phase 9.
- **Some of the settings do nothing:** the screen's size, the details, the gamma
  correction and the super shield. The joystick can't be used in
  a mission, nor can the mouse look up and down.
- **Some keys do nothing:** Pause, Alt with `+` and `-` for the screen's size, and the one for a
  screenshot.
- **A *Standard* install isn't found.** The original reads what such an
  install lacks from the CD. The CD's own `DARK` folder is found.

## Additions outside the game

- **Verify Game Files**, in the launcher, tells a file that's missing or
  damaged. The original finds out only as it opens one.
