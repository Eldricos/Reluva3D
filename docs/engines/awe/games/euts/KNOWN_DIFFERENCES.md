# Evil Under the Sun: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md). The game
isn't playable yet ([PLAN.md](PLAN.md)), so these sections fill as it is.

## By choice

None yet.

## Bugs fixed

None yet.

## Not yet as the original

- **It isn't played yet** ([PLAN.md](PLAN.md)): its files are read, its
  scenes not yet.
- **The movies' colours** are converted as Orient Express's DLL does it,
  not as this game's `binkw32.dll` 1.8s does: off by up to 7 in nearly
  every pixel ([bink.md](../../../../common/video/bink.md)).
- **A character's animations:** ten at once, not fifteen; a layer's
  weight its strongest animation's, where the game adds them up; the
  gestures before an `anim` ease out over 0.3 seconds, not 0.25
  ([systems/characters.md](systems/characters.md)).
- **The dialogue box's choices** are in one column, not laid out in
  columns; a line can be skipped while someone walks or turns for it
  ([systems/dialogue.md](systems/dialogue.md)).
- **The movies' repeat** in the scenes is read and not used
  ([formats/ac3.md](formats/ac3.md)).

## Additions outside the game

None yet.
