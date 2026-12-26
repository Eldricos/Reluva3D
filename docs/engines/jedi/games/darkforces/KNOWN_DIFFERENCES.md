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
- **A player's own list of missions ends** with the agent menu, if it's shorter than the game's. The
  original plays its last mission again, over and over
  ([game-files.md](systems/game-files.md#a-players-own-levels)).
- **The scenes after a cheat to another mission** are that mission's. The original goes on in its list from
  where it was, so the scenes, briefing and next mission are those of the one left
  ([cheats.md](systems/cheats.md)).
- **Sounds and music are added up as they are.** The original's sound engine
  bends loud sums so that they don't go past the card's range, which makes
  the cut scenes' sounds about four fifths as loud as Reluva's.

- **A controller is the joystick.** Its left stick, its first four buttons and its directions stand in for
  what the original reads at the joystick's port. In the menus and cut scenes, where the original takes nothing
  but a button, a controller moves the pointer, presses and leaves.
- **Pause** is the launcher's *Manual Pause*, which is off at first. It stops all that the original's key does.
- **The key for a screenshot** isn't there. In the original it works only with an option on the command line
  (`0x12745`); the launcher has a key of its own for it, F12.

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
- **Frames that are lost.** A switch in the Fuel Station, and the lights at the start of Talay, make the original
  lose part of a frame ([machinery.md](systems/machinery.md#triggers)): lifts, or shots and
  explosions, are a frame behind from then on. In Reluva they aren't.

## Not yet as the original

- **With less graphic detail** 1 to 4 in 100 pixels are other than the original's, along the walls' textures: it
  works out a wall that starts between two of the columns it keeps from another place than Reluva does. With the
  most, as at first, all are the same.
- **A *Standard* install can't be played as it is.** The original reads what it lacks from the CD. In Reluva
  *Import Game...* puts the two into one folder.

## Additions outside the game

- **Game Controls**, in the launcher, gives any key, button or stick to any control, also those that the original
  fixes. *Look Up or Down* there takes the mouse, which the original's settings name but its code never lets
  through ([jedi-cfg.md](formats/jedi-cfg.md#fourth-part-the-controls)).
- **Picture Size, Widescreen and Frame Rate**, in the game's options, are off at first. With them the
  levels have finer edges, more is seen at the sides, and there are pictures between the game's frames
  ([drawing.md](systems/drawing.md#larger-and-wider), [moving.md](systems/moving.md#more-pictures-than-frames)). What
  a mission takes from the picture is taken from these: the map has the walls seen at the sides too, and a shot turns
  towards an enemy that the last one showed. Only one nearly straight ahead counts there
  ([fighting.md](systems/fighting.md)), so a wide screen doesn't help.
- **Continue Game** goes straight to an agent's next mission.

- **Verify Game Files**, in the launcher, tells a file that's missing or
  damaged. The original finds out only as it opens one.
