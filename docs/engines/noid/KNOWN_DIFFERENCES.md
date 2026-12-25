# Avoid the Noid: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md).

## By choice

- **Effects and laughs play at one speed,** 16,576 bits a second, which the
  game aims for on any PC. It really plays them up to a sixth faster on a
  fast one: in DOSBox, at 16,800 set to 1,500 cycles and 18,900 at 9,000
  ([sounds.md](formats/sounds.md#behaviour)).
- **Fades and waits last the same on every PC:** as long as in DOSBox at
  3,000 cycles, where the game's own milliseconds come out true. On a
  faster PC the original's waits run short, and its fades are a quarter
  slower
  ([screens.md](systems/screens.md#time)).
- **Loading takes no time.** The original shows the title while it starts,
  and stops for up to a few seconds after the fade to each floor.
- **Alt-X goes back to the launcher,** where the original goes back to DOS.

## Bugs fixed

- **A rocket and a player at the very left** (at -3 to -1): the original
  looks for where they meet in the wrong place in the screen's memory, and
  leaves black there. Reluva looks where they are
  (`06d2:0a5a`; [noids.md](systems/noids.md#rockets)).
- **A rocket and a player partly off the right side:** the original counts
  on into the next row's left, and so does Reluva; but the original also
  leaves that part of the screen black until something is drawn there.

## Not yet as the original

The game can be played from the street to floor 28, but not won
([PLAN.md](PLAN.md) has what comes next):

- **Floor 29's computer does nothing,** so the door it opens stays shut, and
  nobody gets any further. Floor 30's last door does nothing either.
- **The roof is empty:** no plane, no water balloons, no keys that move, and
  no last scene.
- **There's no sound,** nor the keys that choose it (F3 to F6, F9, S).
- **No joystick** or controller, and the keys can't be changed.

## Additions outside the game

- **Verify Game Files** names every damaged file at once. The original
  stops at the first as it loads it, and can't tell for the four files
  without a checksum.
