# Avoid the Noid: unconfirmed items

What Reluva does that hasn't been checked against the running original.

## Read from the code, not seen running

- **What each effect is for,** but for effect 2, which was heard
  ([sounds.md](formats/sounds.md#behaviour)). The game stands still as long
  as each lasts when it's played, as the films show, all but the water
  balloon's. Hearing the others would settle it.
- **AdLib drums, bends and songs without percussion.** This game's songs
  have none, so only other games' could settle it
  ([adlib-song.md](../../common/audio/adlib-song.md#sources-and-checks)).

## Seen running, not traced in the code

None yet.

## Inferred

- **A held key repeats** as an AT keyboard's does by itself, after half a
  second and 10.9 times a second
  ([screens.md](systems/screens.md#open-questions)). DOSBox passes on the
  repeats of the computer it runs on. A real PC of the time would settle it.
- **Other releases hold the same kinds of files.** One that isn't listed is
  recognised by `NOID.EXE`, `MAN.XXZ` and `NOID.XXZ`, and the last two are
  taken to be packed as version 1.1's are ([packed.md](formats/packed.md)).
  A copy of another release would settle it.
- **This copy is as it was sold.** Its version 1.1 matches published notes
  on that version at every address compared
  ([REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md#methods)), and its
  packed files their CRC-32s. The other four files, among them the program,
  were only compared with this one copy. A second copy would settle it.

## Guessed

None yet.

## Settled

- **How often Noids come in** (2026-12-25): in films of the original with a
  known seed, the same Noids come at the same frames as in Reluva
  ([noids.md](systems/noids.md#sources-and-checks)).
- **What the Noids' rarer animations are** (2026-12-25): read in the code
  that picks them, and seen, but for the plane's
  ([noids.md](systems/noids.md#what-each-does)).
- **What each of the player's animations is** (2026-12-25): read in the code
  that picks them, and those of walking and leaping seen running
  ([player.md](systems/player.md#animations)).
- **The fades' speed** (2026-12-25): measured in DOSBox
  ([screens.md](systems/screens.md#the-fades)).
