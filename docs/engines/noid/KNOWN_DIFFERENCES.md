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

None yet.

## Not yet as the original

The building can be walked from the street to the roof, but it's empty
([PLAN.md](PLAN.md) has what comes next):

- **No Noids, trap doors or phones.** What stands on a floor is shown, and
  does nothing.
- **Every door stands open,** as keys can't be picked up yet.
- **The clock stands at 30:00,** and no pizza is lost.
- **There's no sound,** nor the keys that choose it (F3 to F6, F9, S).
- **No joystick** or controller, and the keys can't be changed.

## Additions outside the game

- **Verify Game Files** names every damaged file at once. The original
  stops at the first as it loads it, and can't tell for the four files
  without a checksum.
