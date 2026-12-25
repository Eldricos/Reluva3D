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
- **The music's instruments** are Reluva's own, or the player's. The
  original's sound card drivers for FM bring theirs, which can't be copied.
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

## Not yet as the original

- **The missions can't be played.** Where one would start, it's seen from there,
  standing still, with a message that says so; and then comes the menu that Esc
  opens in a mission.
- **What stands in a level is as its files have it.** In the original, some
  things look otherwise as soon as the level starts: a land mine is replaced by a
  smaller picture, lights shine, and enemies have moved.
- **Most of the settings do nothing.** They're kept, but only the cut scenes'
  two volumes are about something that's there. The launcher's volumes count
  as well.
- **A *Standard* install isn't found.** The original reads what such an
  install lacks from the CD. The CD's own `DARK` folder is found.

## Additions outside the game

- **Verify Game Files**, in the launcher, tells a file that's missing or
  damaged. The original finds out only as it opens one.
